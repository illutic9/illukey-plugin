#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace illukey
{
    inline constexpr const char* kUpdateManifestUrl =
        "https://raw.githubusercontent.com/illutic9/illukey-plugin/main/version.json";
    inline constexpr const char* kDefaultReleaseUrl =
        "https://github.com/illutic9/illukey-plugin/releases/latest";
    inline constexpr const char* kTelemetryPingUrl =
        "https://illutic.com/api/ping";

    struct UpdateInfo
    {
        bool available = false;
        juce::String latestVersion;
        juce::String message;
        juce::String url;
        juce::String notice;
    };

    /** Kiểm tra cập nhật ngầm từ version.json trên GitHub (tối đa 1 lần mỗi phiên DAW).
        Không bao giờ chặn audio thread hay message thread; mất mạng sẽ bỏ qua im lặng. */
    void checkForUpdatesAsync (std::function<void (const UpdateInfo&)> onResult);

    /** So sánh phiên bản dạng "1.2.3": trả về true nếu remote > current. */
    bool isNewerVersion (const juce::String& current, const juce::String& remote);
}
