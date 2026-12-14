#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace illukey
{
    /** Chuỗi UTF-8 trong source (tiếng Việt) -> juce::String. MSVC cần cờ /utf-8. */
    inline juce::String U8 (const char* s) { return juce::String::fromUTF8 (s); }

    inline constexpr const char* kAppName      = "ILLUKEY by blf.illutic";
    inline constexpr const char* kInstagramUrl = "https://www.instagram.com/blf.illutic/";

    /** ~/Music/YT2FL — thư mục mặc định ban đầu. */
    juce::File defaultOutputDir();

    /** Thư mục lưu nhạc hiện tại (đọc từ <dataDir>/output_dir.txt, mặc định ~/Music/YT2FL). */
    juce::File outputDir();

    /** Lưu thư mục xuất tùy chọn của người dùng vào <dataDir>/output_dir.txt. */
    bool setCustomOutputDir (const juce::File& dir);

    /** %APPDATA%/ILLUKEY (Windows) hoặc ~/Library/Application Support/ILLUKEY (macOS). */
    juce::File dataDir();

    bool isAudioFile (const juce::File& f);
    juce::String audioWildcard();          // "*.aac;*.aif;..."

    /** Như audio_files() bản Python: file nhạc + file nhạc trực tiếp trong thư mục (sắp theo tên). */
    juce::Array<juce::File> collectAudioFiles (const juce::StringArray& paths);

    struct Tag
    {
        double bpm = 0.0;
        juce::String key;
    };

    /** Định dạng BPM làm tròn bước 0.5: "145" khi nguyên, "72.5" khi lẻ. */
    juce::String formatBpm (double bpm);

    /** Đọc "..._140bpm_F#m" hoặc "..._72.5bpm_F#m" ở cuối tên file. */
    std::optional<Tag> readTag (const juce::File& f);

    /** Tên mới theo tag_file(): bỏ tag cũ, thêm _{bpm}bpm_{key}. */
    juce::File taggedFile (const juce::File& f, double bpm, const juce::String& key);

    /** Đổi tên (ghi đè nếu trùng như Path.replace). Trả về file mới hoặc lỗi. */
    juce::Result tagFile (const juce::File& f, double bpm, const juce::String& key, juce::File& renamed);

    /** "140 BPM · F# minor" hoặc "72.5 BPM · F# minor" */
    juce::String describe (double bpm, const juce::String& key);

    bool isYouTubeUrl (const juce::String& url);

    /** Danh sách file nhạc sẵn có trong outputDir, mới nhất trước. */
    juce::Array<juce::File> scanOutputDir();
}
