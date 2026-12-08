#include "UpdateChecker.h"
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
                                auto notice = json.getProperty ("notice", "").toString().trim();

                                if (url.startsWithIgnoreCase ("https://") || url.startsWithIgnoreCase ("http://"))
                                    result.url = url;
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
            }

            juce::CriticalSection lock;
            bool started = false;
            bool completed = false;
            UpdateInfo cached;
            std::vector<std::function<void (const UpdateInfo&)>> callbacks;
        };

        JUCE_IMPLEMENT_SINGLETON (UpdateManager)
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
}
