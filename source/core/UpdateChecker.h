#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace illukey
{
    inline constexpr const char* kUpdateManifestUrl =
        "https://raw.githubusercontent.com/illutic9/illukey-plugin/main/version.json";
    inline constexpr const char* kDefaultReleaseUrl =
        "https://github.com/illutic9/illukey-plugin/releases/latest";
    inline constexpr const char* kDefaultMacInstallerUrl =
        "https://github.com/illutic9/illukey-plugin/releases/download/latest/ILLUKEY-macOS-arm64-Installer.pkg";
    inline constexpr const char* kDefaultWinInstallerUrl =
        "https://github.com/illutic9/illukey-plugin/releases/download/latest/ILLUKEY-Windows-Setup.exe";
    inline constexpr const char* kTelemetryPingUrl =
        "https://illutic.com/api/ping";

    struct UpdateInfo
    {
        bool available = false;
        juce::String latestVersion;
        juce::String message;
        juce::String url;
        juce::String macUrl;
        juce::String winUrl;
        juce::String notice;

        juce::String installerUrlForCurrentOs() const
        {
           #if JUCE_MAC
            return macUrl.isNotEmpty() ? macUrl : juce::String (kDefaultMacInstallerUrl);
           #elif JUCE_WINDOWS
            return winUrl.isNotEmpty() ? winUrl : juce::String (kDefaultWinInstallerUrl);
           #else
            return url.isNotEmpty() ? url : juce::String (kDefaultReleaseUrl);
           #endif
        }
    };

    /** Kiểm tra cập nhật ngầm từ version.json trên GitHub (tối đa 1 lần mỗi phiên DAW).
        Không bao giờ chặn audio thread hay message thread; mất mạng sẽ bỏ qua im lặng. */
    void checkForUpdatesAsync (std::function<void (const UpdateInfo&)> onResult);

    /** Tải trực tiếp bộ cài (.pkg trên macOS / .exe trên Windows) ở luồng nền và tự mở cài đặt.
        onProgress(ratio 0..1, downloadedBytes, totalBytes), onDone(ok, messageOrError). */
    void downloadAndLaunchInstallerAsync (
        const juce::String& installerUrl,
        const juce::String& versionLabel,
        std::function<void (float, juce::int64, juce::int64)> onProgress,
        std::function<void (bool, const juce::String&)> onDone);

    /** So sánh phiên bản dạng "1.2.3": trả về true nếu remote > current. */
    bool isNewerVersion (const juce::String& current, const juce::String& remote);
}
