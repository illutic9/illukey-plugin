#include "UpdateChecker.h"
#include "Engine.h"
#include <juce_events/juce_events.h>
#include <tuple>

namespace illukey
{
    namespace
    {
        std::tuple<int, int, int> parseSemver (const juce::String& v)
        {
            auto clean = v.trim();
            if (clean.startsWithIgnoreCase ("v"))
                clean = clean.substring (1);
            clean = clean.upToFirstOccurrenceOf ("-", false, false);

            juce::StringArray parts;
            parts.addTokens (clean, ".", "");
            int maj = parts.size() > 0 ? parts[0].getIntValue() : 0;
            int min = parts.size() > 1 ? parts[1].getIntValue() : 0;
            int pat = parts.size() > 2 ? parts[2].getIntValue() : 0;
            return { maj, min, pat };
        }

        // Quản lý luồng kiểm tra trong DeletedAtShutdown để dừng sạch trước khi VST3 DLL unload
        class UpdateManager final : private juce::DeletedAtShutdown,
                                    private juce::Thread
        {
        public:
            UpdateManager() : juce::Thread ("ILLUKEY-UpdateCheck") {}

            ~UpdateManager() override
            {
                signalThreadShouldExit();
                stopThread (3000);
                clearSingletonInstance();
            }

            void request (std::function<void (const UpdateInfo&)> cb)
            {
                bool alreadyDone = false;
                UpdateInfo snapshot;
                bool needStart = false;

                {
                    const juce::ScopedLock sl (lock);
                    if (completed)
                    {
                        alreadyDone = true;
                        snapshot = cached;
                    }
                    else
                    {
                        callbacks.push_back (std::move (cb));
                        if (! started)
                        {
                            started = true;
                            needStart = true;
                        }
                    }
                }

                if (alreadyDone)
                {
                    if (cb)
                        cb (snapshot);
                    return;
                }

                if (needStart)
                    startThread (juce::Thread::Priority::low);
            }

            JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL (UpdateManager)

        private:
            void sendAnonymousPing()
            {
                if (threadShouldExit())
                    return;

                auto dir = EngineRunner::expectedDir();
                auto idFile = dir.getChildFile ("device_id.txt");
                juce::String deviceId;
                if (idFile.existsAsFile())
                    deviceId = idFile.loadFileAsString().trim();

                if (deviceId.length() < 8 || deviceId.length() > 64)
                {
                    deviceId = juce::Uuid().toString();
                    dir.createDirectory();
                    idFile.replaceWithText (deviceId);
                }

               #if JUCE_MAC
                const juce::String osName ("macOS");
               #elif JUCE_WINDOWS
                const juce::String osName ("Windows");
               #else
                const juce::String osName ("Other");
               #endif

                auto postBody = "id=" + juce::URL::addEscapeChars (deviceId, true)
                              + "&v=" + juce::URL::addEscapeChars (ILLUKEY_VERSION_STRING, true)
                              + "&os=" + juce::URL::addEscapeChars (osName, true);

                auto url = juce::URL (kTelemetryPingUrl).withPOSTData (postBody);
                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                .withConnectionTimeoutMs (4000)
                                .withNumRedirectsToFollow (2)
                                .withExtraHeaders ("Content-Type: application/x-www-form-urlencoded\r\n");

                if (auto stream = url.createInputStream (opts))
                    stream->readEntireStreamAsString();
            }

            void run() override
            {
                UpdateInfo result;
                result.url = kDefaultReleaseUrl;

                if (! threadShouldExit())
                {
                    auto bustUrl = juce::String (kUpdateManifestUrl)
                                   + "?t=" + juce::String (juce::Time::currentTimeMillis() / 1000);
                    auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                    .withConnectionTimeoutMs (5000)
                                    .withNumRedirectsToFollow (3);

                    if (auto stream = juce::URL (bustUrl).createInputStream (opts))
                    {
                        if (! threadShouldExit())
                        {
                            auto text = stream->readEntireStreamAsString();
                            auto json = juce::JSON::parse (text);
                            if (json.isObject())
                            {
                                auto latest = json.getProperty ("version", "").toString().trim();
                                auto msg    = json.getProperty ("message", "").toString().trim();
                                auto url    = json.getProperty ("url", "").toString().trim();
                                auto macUrl = json.getProperty ("macUrl", "").toString().trim();
                                auto winUrl = json.getProperty ("winUrl", "").toString().trim();
                                auto notice = json.getProperty ("notice", "").toString().trim();

                                if (url.startsWithIgnoreCase ("https://") || url.startsWithIgnoreCase ("http://"))
                                    result.url = url;
                                if (macUrl.startsWithIgnoreCase ("https://"))
                                    result.macUrl = macUrl;
                                if (winUrl.startsWithIgnoreCase ("https://"))
                                    result.winUrl = winUrl;
                                result.latestVersion = latest;
                                result.message = msg;
                                result.notice = notice;
                                result.available = isNewerVersion (ILLUKEY_VERSION_STRING, latest);
                            }
                        }
                    }
                }

                std::vector<std::function<void (const UpdateInfo&)>> pending;
                {
                    const juce::ScopedLock sl (lock);
                    cached = result;
                    completed = true;
                    pending.swap (callbacks);
                }

                if (threadShouldExit())
                    return;

                juce::MessageManager::callAsync ([cbs = std::move (pending), result]()
                {
                    for (const auto& fn : cbs)
                        if (fn)
                            fn (result);
                });

                // Gửi ping ẩn danh nhẹ (mã UUID ngẫu nhiên, phiên bản, HĐH) để thống kê người dùng
                sendAnonymousPing();
            }

            juce::CriticalSection lock;
            bool started = false;
            bool completed = false;
            UpdateInfo cached;
            std::vector<std::function<void (const UpdateInfo&)>> callbacks;
        };

        JUCE_IMPLEMENT_SINGLETON (UpdateManager)

        // Luồng tải trực tiếp bộ cài (.pkg/.exe) trong DeletedAtShutdown để dừng sạch khi đóng DAW
        class InstallerDownloader final : private juce::DeletedAtShutdown,
                                          private juce::Thread
        {
        public:
            InstallerDownloader() : juce::Thread ("ILLUKEY-UpdaterDL") {}

            ~InstallerDownloader() override
            {
                signalThreadShouldExit();
                stopThread (3000);
                clearSingletonInstance();
            }

            void startDownload (const juce::String& url,
                                const juce::String& ver,
                                std::function<void (float, juce::int64, juce::int64)> progressCb,
                                std::function<void (bool, const juce::String&)> doneCb)
            {
                if (isThreadRunning())
                {
                    if (doneCb)
                        doneCb (false, juce::String::fromUTF8 ("Đang tải bản cập nhật rồi, chờ xíu nhé!"));
                    return;
                }

                targetUrl = url;
                versionStr = ver;
                onProgress = std::move (progressCb);
                onDone = std::move (doneCb);
                startThread (juce::Thread::Priority::normal);
            }

            JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL (InstallerDownloader)

        private:
            void notifyDone (bool ok, const juce::String& msg)
            {
                auto cb = std::move (onDone);
                onProgress = {};
                if (cb && ! threadShouldExit())
                {
                    juce::MessageManager::callAsync ([cb = std::move (cb), ok, msg]() { cb (ok, msg); });
                }
            }

            void run() override
            {
                auto updateDir = EngineRunner::expectedDir().getChildFile ("updates");
                updateDir.createDirectory();

               #if JUCE_MAC
                const juce::String fileName ("ILLUKEY-macOS-arm64-Installer.pkg");
               #elif JUCE_WINDOWS
                const juce::String fileName ("ILLUKEY-Windows-Setup.exe");
               #else
                const juce::String fileName ("ILLUKEY-Installer.bin");
               #endif

                auto finalFile = updateDir.getChildFile (fileName);
                auto partFile  = updateDir.getChildFile (fileName + ".part");
                partFile.deleteFile();

                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (15000)
                                .withNumRedirectsToFollow (6);

                auto stream = juce::URL (targetUrl).createInputStream (opts);
                if (stream == nullptr)
                {
                    notifyDone (false, juce::String::fromUTF8 ("Không kết nối được máy chủ tải. Hãy kiểm tra mạng hoặc tải từ illutic.com."));
                    return;
                }

                const juce::int64 totalBytes = stream->getTotalLength();
                juce::FileOutputStream out (partFile);
                if (! out.openedOk())
                {
                    notifyDone (false, juce::String::fromUTF8 ("Không ghi được file tạm vào thư mục cập nhật."));
                    return;
                }

                constexpr int kBufSize = 65536;
                juce::HeapBlock<char> buf (kBufSize);
                juce::int64 downloaded = 0;
                juce::int64 lastReportMs = 0;

                while (! threadShouldExit() && ! stream->isExhausted())
                {
                    const int n = stream->read (buf.getData(), kBufSize);
                    if (n <= 0)
                        break;
                    if (! out.write (buf.getData(), (size_t) n))
                    {
                        out.flush();
                        partFile.deleteFile();
                        notifyDone (false, juce::String::fromUTF8 ("Ổ đĩa đầy hoặc lỗi ghi file khi tải bản cập nhật."));
                        return;
                    }
                    downloaded += n;

                    const auto nowMs = juce::Time::getMillisecondCounterHiRes();
                    if (onProgress && (nowMs - (double) lastReportMs > 120.0))
                    {
                        lastReportMs = (juce::int64) nowMs;
                        float ratio = (totalBytes > 0)
                                          ? juce::jlimit (0.0f, 0.99f, (float) ((double) downloaded / (double) totalBytes))
                                          : 0.0f;
                        auto cb = onProgress;
                        juce::MessageManager::callAsync ([cb, ratio, downloaded, totalBytes]()
                        {
                            cb (ratio, downloaded, totalBytes);
                        });
                    }
                }

                out.flush();

                if (threadShouldExit())
                {
                    partFile.deleteFile();
                    return;
                }

                // Kiểm tra file hợp lệ (> 5 MB, tránh trường hợp CDN trả trang HTML lỗi)
                if (downloaded < 5 * 1024 * 1024 || (totalBytes > 0 && downloaded < totalBytes))
                {
                    partFile.deleteFile();
                    notifyDone (false, juce::String::fromUTF8 ("Tải bị ngắt giữa chừng. Bấm 'Cập nhật' để thử lại nhé!"));
                    return;
                }

                finalFile.deleteFile();
                if (! partFile.moveFileTo (finalFile))
                {
                    partFile.deleteFile();
                    notifyDone (false, juce::String::fromUTF8 ("Không lưu được file cài đặt vừa tải."));
                    return;
                }

                // Tự động mở bộ cài đặt cho hệ điều hành hiện tại
               #if JUCE_WINDOWS
                const bool launched = finalFile.startAsProcess ("/SILENT");
               #else
                const bool launched = finalFile.startAsProcess();
               #endif

                if (! launched)
                {
                    finalFile.revealToUser();
                    notifyDone (true, juce::String::fromUTF8 ("Đã tải xong! Hãy mở file vừa hiện lên để cài đặt."));
                    return;
                }

                notifyDone (true, juce::String::fromUTF8 ("Đã mở bộ cài ") + versionStr
                                + juce::String::fromUTF8 ("! Hoàn tất cài đặt rồi mở lại DAW để dùng bản mới."));
            }

            juce::String targetUrl;
            juce::String versionStr;
            std::function<void (float, juce::int64, juce::int64)> onProgress;
            std::function<void (bool, const juce::String&)> onDone;
        };

        JUCE_IMPLEMENT_SINGLETON (InstallerDownloader)
    }

    bool isNewerVersion (const juce::String& current, const juce::String& remote)
    {
        if (remote.trim().isEmpty())
            return false;
        return parseSemver (remote) > parseSemver (current);
    }

    void checkForUpdatesAsync (std::function<void (const UpdateInfo&)> onResult)
    {
        if (auto* mgr = UpdateManager::getInstance())
            mgr->request (std::move (onResult));
    }

    void downloadAndLaunchInstallerAsync (
        const juce::String& installerUrl,
        const juce::String& versionLabel,
        std::function<void (float, juce::int64, juce::int64)> onProgress,
        std::function<void (bool, const juce::String&)> onDone)
    {
        if (auto* dl = InstallerDownloader::getInstance())
            dl->startDownload (installerUrl, versionLabel, std::move (onProgress), std::move (onDone));
    }
}
