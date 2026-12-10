#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <vector>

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
    inline constexpr const char* kDefaultMacPluginOnlyUrl =
        "https://github.com/illutic9/illukey-plugin/releases/download/latest/ILLUKEY-macOS-Plugin-Only.pkg";
    inline constexpr const char* kDefaultWinPluginOnlyUrl =
        "https://github.com/illutic9/illukey-plugin/releases/download/latest/ILLUKEY-Windows-Plugin-Only.exe";
    inline constexpr const char* kTelemetryPingUrl =
        "https://illutic.com/api/ping";

    /** Một file lẻ (model AI / script Python) trong danh sách cập nhật tăng dần. */
    struct DeltaFile
    {
        juce::String relativePath; // ví dụ: "checkpoints/new_model.pt" hoặc "scripts/analysis.py"
        juce::String url;
        juce::String sha256;
        juce::int64  size = 0;
    };

    struct UpdateInfo
    {
        bool available = false;
        bool needPluginUpdate = false;
        bool needFullRuntime = false;
        int  remoteRuntimeVersion = 1;

        juce::String latestVersion;
        juce::String message;
        juce::String url;
        juce::String macUrl;
        juce::String winUrl;
        juce::String pluginOnlyMacUrl;
        juce::String pluginOnlyWinUrl;
        juce::String notice;

        /** Chỉ gồm những file CHƯA CÓ hoặc KHÁC SHA-256 trên máy người dùng. */
        std::vector<DeltaFile> pendingFiles;

        juce::String fullInstallerUrlForCurrentOs() const
        {
           #if JUCE_MAC
            return macUrl.isNotEmpty() ? macUrl : juce::String (kDefaultMacInstallerUrl);
           #elif JUCE_WINDOWS
            return winUrl.isNotEmpty() ? winUrl : juce::String (kDefaultWinInstallerUrl);
           #else
            return url.isNotEmpty() ? url : juce::String (kDefaultReleaseUrl);
           #endif
        }

        juce::String pluginOnlyUrlForCurrentOs() const
        {
           #if JUCE_MAC
            return pluginOnlyMacUrl.isNotEmpty() ? pluginOnlyMacUrl : juce::String (kDefaultMacPluginOnlyUrl);
           #elif JUCE_WINDOWS
            return pluginOnlyWinUrl.isNotEmpty() ? pluginOnlyWinUrl : juce::String (kDefaultWinPluginOnlyUrl);
           #else
            return url.isNotEmpty() ? url : juce::String (kDefaultReleaseUrl);
           #endif
        }
    };

    /** Kiểm tra cập nhật tăng dần ngầm từ version.json trên GitHub (so sánh version + SHA-256).
        Không bao giờ chặn audio thread hay message thread; mất mạng sẽ bỏ qua im lặng. */
    void checkForUpdatesAsync (std::function<void (const UpdateInfo&)> onResult);

    /** Thực hiện cập nhật tăng dần:
        1) Chỉ tải các file mới/thay đổi trong info.pendingFiles (xác thực SHA-256) vào overrides/.
        2) Nếu cần cập nhật bản plugin C++ mà không đổi runtime -> chỉ tải gói Plugin-Only (~4 MB).
        3) Chỉ tải gói Full (~360 MB) nếu runtimeVersion tăng. */
    void downloadAndApplyDeltaUpdateAsync (
        const UpdateInfo& info,
        const juce::String& versionLabel,
        std::function<void (float, const juce::String&)> onProgress,
        std::function<void (bool, const juce::String&)> onDone);

    /** So sánh phiên bản dạng "1.2.3": trả về true nếu remote > current. */
    bool isNewerVersion (const juce::String& current, const juce::String& remote);
}
