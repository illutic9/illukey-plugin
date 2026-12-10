#include "UpdateChecker.h"
#include "Engine.h"
#include <juce_cryptography/juce_cryptography.h>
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

        bool isSafeRelativePath (const juce::String& rel)
        {
            if (rel.isEmpty() || rel.startsWith ("/") || rel.startsWith ("\\") || rel.contains (":"))
                return false;
            if (rel.contains (".."))
                return false;
            return true;
        }

        juce::String fileSha256Hex (const juce::File& f)
        {
            if (! f.existsAsFile())
                return {};
            return juce::SHA256 (f).toHexString().toLowerCase();
        }

        int readLocalRuntimeVersion()
        {
            auto f = EngineRunner::expectedDir().getChildFile ("updates").getChildFile ("runtime_version.txt");
            if (f.existsAsFile())
                return juce::jmax (1, f.loadFileAsString().trim().getIntValue());
            return 1;
        }

        void writeLocalRuntimeVersion (int ver)
        {
            auto dir = EngineRunner::expectedDir().getChildFile ("updates");
            dir.createDirectory();
            dir.getChildFile ("runtime_version.txt").replaceWithText (juce::String (ver));
        }

        /** Kiểm tra xem file delta đã tồn tại đúng SHA-256 trên máy chưa (trong overrides/ hoặc engine/). */
        bool isDeltaFileUpToDate (const DeltaFile& df)
        {
            auto dataDir = EngineRunner::expectedDir();
            auto ovFile = dataDir.getChildFile ("overrides").getChildFile (df.relativePath);
            if (ovFile.existsAsFile())
            {
                if (df.sha256.isEmpty())
                    return true;
                if (fileSha256Hex (ovFile) == df.sha256.toLowerCase())
                    return true;
            }

            // Kiểm tra bản cài sẵn trong thư mục engine (tránh tải lại file model đã đóng gói sẵn)
            if (df.sha256.isNotEmpty())
            {
                auto engFile1 = dataDir.getChildFile ("engine").getChildFile (df.relativePath);
                if (engFile1.existsAsFile() && fileSha256Hex (engFile1) == df.sha256.toLowerCase())
                    return true;
                auto engFile2 = dataDir.getChildFile ("engine").getChildFile ("_internal").getChildFile (df.relativePath);
                if (engFile2.existsAsFile() && fileSha256Hex (engFile2) == df.sha256.toLowerCase())
                    return true;
            }
            return false;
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
                                auto poMac  = json.getProperty ("pluginOnlyMacUrl", "").toString().trim();
                                auto poWin  = json.getProperty ("pluginOnlyWinUrl", "").toString().trim();
                                auto notice = json.getProperty ("notice", "").toString().trim();
                                const int rtVer = juce::jmax (1, (int) json.getProperty ("runtimeVersion", 1));

                                if (url.startsWithIgnoreCase ("https://") || url.startsWithIgnoreCase ("http://"))
                                    result.url = url;
                                if (macUrl.startsWithIgnoreCase ("https://"))
                                    result.macUrl = macUrl;
                                if (winUrl.startsWithIgnoreCase ("https://"))
                                    result.winUrl = winUrl;
                                if (poMac.startsWithIgnoreCase ("https://"))
                                    result.pluginOnlyMacUrl = poMac;
                                if (poWin.startsWithIgnoreCase ("https://"))
                                    result.pluginOnlyWinUrl = poWin;

                                result.latestVersion = latest;
                                result.message = msg;
                                result.notice = notice;
                                result.remoteRuntimeVersion = rtVer;
                                result.needPluginUpdate = isNewerVersion (ILLUKEY_VERSION_STRING, latest);
                                result.needFullRuntime = (rtVer > readLocalRuntimeVersion());

                                // Quét danh sách file delta (model/script): chỉ xếp hàng tải file chưa có hoặc khác SHA-256
                                if (auto* arr = json.getProperty ("files", juce::var()).getArray())
                                {
                                    for (const auto& item : *arr)
                                    {
                                        if (threadShouldExit())
                                            break;
                                        if (! item.isObject())
                                            continue;
                                        DeltaFile df;
                                        df.relativePath = item.getProperty ("path", "").toString().trim();
                                        df.url          = item.getProperty ("url", "").toString().trim();
                                        df.sha256       = item.getProperty ("sha256", "").toString().trim().toLowerCase();
                                        df.size         = (juce::int64) item.getProperty ("size", 0);

                                        if (! isSafeRelativePath (df.relativePath) || ! df.url.startsWithIgnoreCase ("https://"))
                                            continue;
                                        if (! isDeltaFileUpToDate (df))
                                            result.pendingFiles.push_back (std::move (df));
                                    }
                                }

                                result.available = result.needPluginUpdate
                                                || result.needFullRuntime
                                                || ! result.pendingFiles.empty();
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

                sendAnonymousPing();
            }

            juce::CriticalSection lock;
            bool started = false;
            bool completed = false;
            UpdateInfo cached;
            std::vector<std::function<void (const UpdateInfo&)>> callbacks;
        };

        JUCE_IMPLEMENT_SINGLETON (UpdateManager)

        // Luồng cập nhật tăng dần (chỉ tải file mới/thay đổi + gói Plugin-Only ~4 MB nếu đổi UI)
        class DeltaUpdater final : private juce::DeletedAtShutdown,
                                   private juce::Thread
        {
        public:
            DeltaUpdater() : juce::Thread ("ILLUKEY-DeltaUpdater") {}

            ~DeltaUpdater() override
            {
                signalThreadShouldExit();
                stopThread (3000);
                clearSingletonInstance();
            }

            void start (const UpdateInfo& info,
                        const juce::String& ver,
                        std::function<void (float, const juce::String&)> progressCb,
                        std::function<void (bool, const juce::String&)> doneCb)
            {
                if (isThreadRunning())
                {
                    if (doneCb)
                        doneCb (false, juce::String::fromUTF8 ("Đang cập nhật rồi, chờ xíu nhé!"));
                    return;
                }

                plan = info;
                versionStr = ver;
                onProgress = std::move (progressCb);
                onDone = std::move (doneCb);
                startThread (juce::Thread::Priority::normal);
            }

            JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL (DeltaUpdater)

        private:
            void postProgress (float ratio, const juce::String& text)
            {
                if (onProgress && ! threadShouldExit())
                {
                    auto fn = onProgress;
                    juce::MessageManager::callAsync ([fn, ratio, text]() { fn (ratio, text); });
                }
            }

            void postDone (bool ok, const juce::String& msg)
            {
                auto fn = std::move (onDone);
                onProgress = {};
                if (fn && ! threadShouldExit())
                {
                    juce::MessageManager::callAsync ([fn = std::move (fn), ok, msg]() { fn (ok, msg); });
                }
            }

            bool downloadSingleFile (const juce::String& url,
                                     const juce::File& destFile,
                                     const juce::String& expectedSha256,
                                     juce::int64 minBytes,
                                     float progressStart,
                                     float progressSpan,
                                     const juce::String& label,
                                     juce::String& errOut)
            {
                destFile.getParentDirectory().createDirectory();
                auto partFile = destFile.getSiblingFile (destFile.getFileName() + ".part");
                partFile.deleteFile();

                auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                .withConnectionTimeoutMs (15000)
                                .withNumRedirectsToFollow (6);

                auto stream = juce::URL (url).createInputStream (opts);
                if (stream == nullptr)
                {
                    errOut = juce::String::fromUTF8 ("Không kết nối được để tải ") + label + ".";
                    return false;
                }

                const juce::int64 totalBytes = stream->getTotalLength();
                juce::FileOutputStream out (partFile);
                if (! out.openedOk())
                {
                    errOut = juce::String::fromUTF8 ("Không ghi được file tạm: ") + label;
                    return false;
                }

                constexpr int kBufSize = 65536;
                juce::HeapBlock<char> buf (kBufSize);
                juce::int64 downloaded = 0;
                double lastReportMs = 0.0;

                while (! threadShouldExit() && ! stream->isExhausted())
                {
                    const int n = stream->read (buf.getData(), kBufSize);
                    if (n <= 0)
                        break;
                    if (! out.write (buf.getData(), (size_t) n))
                    {
                        out.flush();
                        partFile.deleteFile();
                        errOut = juce::String::fromUTF8 ("Lỗi ghi đĩa khi tải ") + label + ".";
                        return false;
                    }
                    downloaded += n;

                    const double nowMs = juce::Time::getMillisecondCounterHiRes();
                    if (nowMs - lastReportMs > 120.0)
                    {
                        lastReportMs = nowMs;
                        const float localRatio = (totalBytes > 0)
                                                     ? juce::jlimit (0.0f, 0.99f, (float) ((double) downloaded / (double) totalBytes))
                                                     : 0.5f;
                        const float overall = juce::jlimit (0.0f, 0.99f, progressStart + localRatio * progressSpan);
                        juce::String sizeStr;
                        if (totalBytes >= 1024 * 1024)
                            sizeStr = juce::String ((int) (downloaded / (1024 * 1024))) + "/"
                                    + juce::String ((int) (totalBytes / (1024 * 1024))) + " MB";
                        else if (totalBytes > 0)
                            sizeStr = juce::String ((int) (downloaded / 1024)) + "/"
                                    + juce::String ((int) (totalBytes / 1024)) + " KB";
                        else
                            sizeStr = juce::String ((int) (downloaded / 1024)) + " KB";

                        postProgress (overall, juce::String::fromUTF8 ("Đang tải ") + label + " (" + sizeStr + ")...");
                    }
                }

                out.flush();

                if (threadShouldExit())
                {
                    partFile.deleteFile();
                    return false;
                }

                if (downloaded < minBytes || (totalBytes > 0 && downloaded < totalBytes))
                {
                    partFile.deleteFile();
                    errOut = juce::String::fromUTF8 ("Tải ") + label + juce::String::fromUTF8 (" bị gián đoạn. Bấm Cập nhật để thử lại!");
                    return false;
                }

                if (expectedSha256.isNotEmpty())
                {
                    const auto actual = fileSha256Hex (partFile);
                    if (actual != expectedSha256.toLowerCase())
                    {
                        partFile.deleteFile();
                        errOut = juce::String::fromUTF8 ("File tải về sai mã SHA-256: ") + label;
                        return false;
                    }
                }

                destFile.deleteFile();
                if (! partFile.moveFileTo (destFile))
                {
                    partFile.deleteFile();
                    errOut = juce::String::fromUTF8 ("Không thể lưu file cập nhật: ") + label;
                    return false;
                }

                return true;
            }

            void run() override
            {
                const int nDelta = (int) plan.pendingFiles.size();
                const bool needBinary = plan.needPluginUpdate || plan.needFullRuntime;
                const int totalSteps = nDelta + (needBinary ? 1 : 0);

                if (totalSteps == 0)
                {
                    postDone (true, juce::String::fromUTF8 ("Bạn đã ở phiên bản mới nhất rồi!"));
                    return;
                }

                const float stepSpan = 1.0f / (float) totalSteps;
                int stepIdx = 0;

                // 1) Tải từng file delta mới/thay đổi vào <dataDir>/overrides/ (giữ nguyên toàn bộ file cũ!)
                auto overridesRoot = EngineRunner::expectedDir().getChildFile ("overrides");
                for (const auto& df : plan.pendingFiles)
                {
                    if (threadShouldExit())
                        return;

                    auto dest = overridesRoot.getChildFile (df.relativePath);
                    auto shortName = dest.getFileName();
                    juce::String err;
                    if (! downloadSingleFile (df.url, dest, df.sha256, 1,
                                              stepIdx * stepSpan, stepSpan, shortName, err))
                    {
                        postDone (false, err);
                        return;
                    }
                    ++stepIdx;
                }

                // Nếu CHỈ cập nhật file model/script (không sửa binary plugin C++), xong luôn không cần tắt DAW!
                if (! needBinary)
                {
                    postDone (true, juce::String::fromUTF8 ("Đã cập nhật xong ") + juce::String (nDelta)
                                    + juce::String::fromUTF8 (" file mới! Dùng ngay không cần khởi động lại DAW."));
                    return;
                }

                // 2) Tải gói Plugin-Only (~4 MB) nếu không đổi runtime, hoặc Full (~360 MB) nếu đổi runtime
                auto updateDir = EngineRunner::expectedDir().getChildFile ("updates");
                updateDir.createDirectory();

                const bool useFull = plan.needFullRuntime;
                const auto url = useFull ? plan.fullInstallerUrlForCurrentOs()
                                         : plan.pluginOnlyUrlForCurrentOs();
                const juce::int64 minBytes = useFull ? (5 * 1024 * 1024) : (200 * 1024);

               #if JUCE_MAC
                const juce::String fileName = useFull ? "ILLUKEY-macOS-arm64-Installer.pkg"
                                                      : "ILLUKEY-macOS-Plugin-Only.pkg";
               #elif JUCE_WINDOWS
                const juce::String fileName = useFull ? "ILLUKEY-Windows-Setup.exe"
                                                      : "ILLUKEY-Windows-Plugin-Only.exe";
               #else
                const juce::String fileName = "ILLUKEY-Update.bin";
               #endif

                auto installerFile = updateDir.getChildFile (fileName);
                const auto pkgLabel = useFull ? (versionStr + " (Full)")
                                              : (versionStr + " (Plugin-Only)");
                juce::String err;
                if (! downloadSingleFile (url, installerFile, {}, minBytes,
                                          stepIdx * stepSpan, stepSpan, pkgLabel, err))
                {
                    postDone (false, err);
                    return;
                }

                if (useFull)
                    writeLocalRuntimeVersion (plan.remoteRuntimeVersion);

               #if JUCE_WINDOWS
                const bool launched = installerFile.startAsProcess ("/SILENT");
               #else
                const bool launched = installerFile.startAsProcess();
               #endif

                if (! launched)
                {
                    installerFile.revealToUser();
                    postDone (true, juce::String::fromUTF8 ("Đã tải xong gói cập nhật! Mở file vừa hiện lên để hoàn tất."));
                    return;
                }

                postDone (true, juce::String::fromUTF8 ("Đã mở cập nhật ") + versionStr
                                + juce::String::fromUTF8 (" (giữ nguyên toàn bộ engine & nhạc cũ)! Hoàn tất rồi mở lại DAW."));
            }

            UpdateInfo plan;
            juce::String versionStr;
            std::function<void (float, const juce::String&)> onProgress;
            std::function<void (bool, const juce::String&)> onDone;
        };

        JUCE_IMPLEMENT_SINGLETON (DeltaUpdater)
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

    void downloadAndApplyDeltaUpdateAsync (
        const UpdateInfo& info,
        const juce::String& versionLabel,
        std::function<void (float, const juce::String&)> onProgress,
        std::function<void (bool, const juce::String&)> onDone)
    {
        if (auto* u = DeltaUpdater::getInstance())
            u->start (info, versionLabel, std::move (onProgress), std::move (onDone));
    }
}
