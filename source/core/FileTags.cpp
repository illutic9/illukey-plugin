#include "FileTags.h"
#include <regex>

namespace illukey
{
    static const char* const kAudioExt[] = { ".mp3", ".wav", ".flac", ".m4a", ".aac", ".ogg", ".aif", ".aiff" };

    juce::File outputDir()
    {
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                   .getChildFile ("Music").getChildFile ("YT2FL");
    }

    juce::File dataDir()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Application Support").getChildFile ("ILLUKEY");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("ILLUKEY");
       #endif
    }

    bool isAudioFile (const juce::File& f)
    {
        auto ext = f.getFileExtension().toLowerCase();
        for (auto* e : kAudioExt)
            if (ext == e)
                return true;
        return false;
    }

    juce::String audioWildcard()
    {
        juce::StringArray s;
        for (auto* e : kAudioExt)
            s.add (juce::String ("*") + e);
        s.sort (true);
        return s.joinIntoString (";");
    }

    juce::Array<juce::File> collectAudioFiles (const juce::StringArray& paths)
    {
        juce::Array<juce::File> out;
        for (auto& p : paths)
        {
            juce::File f (p);
            if (f.isDirectory())
            {
                auto kids = f.findChildFiles (juce::File::findFiles, false, "*", juce::File::FollowSymlinks::no);
                juce::Array<juce::File> audio;
                for (auto& k : kids)
                    if (isAudioFile (k))
                        audio.add (k);
                // sorted() của Python so sánh đường dẫn theo mã ký tự
                std::sort (audio.begin(), audio.end(), [] (const juce::File& a, const juce::File& b)
                           { return a.getFullPathName().compare (b.getFullPathName()) < 0; });
                out.addArray (audio);
            }
            else if (isAudioFile (f))
            {
                out.add (f);
            }
        }
        return out;
    }

    static const std::regex& tagRegex()
    {
        static const std::regex r ("_([0-9]+)bpm_([A-G]#?m?)$");
        return r;
    }

    std::optional<Tag> readTag (const juce::File& f)
    {
        const std::string stem = f.getFileNameWithoutExtension().toStdString();
        std::smatch m;
        if (std::regex_search (stem, m, tagRegex()))
        {
            Tag t;
            t.bpm = juce::String (m[1].str()).getIntValue();
            t.key = juce::String (m[2].str());
            return t;
        }
        return std::nullopt;
    }

    juce::File taggedFile (const juce::File& f, int bpm, const juce::String& key)
    {
        const std::string stem = f.getFileNameWithoutExtension().toStdString();
        const auto base = juce::String::fromUTF8 (std::regex_replace (stem, tagRegex(), "").c_str());
        return f.getSiblingFile (base + "_" + juce::String (bpm) + "bpm_" + key + f.getFileExtension());
    }

    juce::Result tagFile (const juce::File& f, int bpm, const juce::String& key, juce::File& renamed)
    {
        auto target = taggedFile (f, bpm, key);
        if (target == f)
        {
            renamed = f;
            return juce::Result::ok();
        }
        if (! f.existsAsFile())
            return juce::Result::fail (U8 ("Không thấy file ") + f.getFileName());
        // moveFileTo xoá file đích nếu đã có (giống Path.replace)
        if (! f.moveFileTo (target))
            return juce::Result::fail (U8 ("Không đổi tên được ") + f.getFileName());
        renamed = target;
        return juce::Result::ok();
    }

    juce::String describe (int bpm, const juce::String& key)
    {
        auto name = key.endsWith ("m") ? key.dropLastCharacters (1) + " minor" : key + " major";
        return juce::String (bpm) + " BPM " + U8 ("·") + " " + name;
    }

    bool isYouTubeUrl (const juce::String& urlIn)
    {
        auto url = urlIn.trim();
        auto schemeEnd = url.indexOf ("://");
        if (schemeEnd <= 0)
            return false;
        auto scheme = url.substring (0, schemeEnd).toLowerCase();
        if (scheme != "http" && scheme != "https")
            return false;
        auto rest = url.substring (schemeEnd + 3);
        auto hostEnd = rest.indexOfAnyOf ("/?#");
        auto host = hostEnd >= 0 ? rest.substring (0, hostEnd) : rest;
        if (host.containsChar ('@'))
            host = host.fromLastOccurrenceOf ("@", false, false);
        if (host.startsWithChar ('['))
            return false;
        if (host.containsChar (':'))
            host = host.upToFirstOccurrenceOf (":", false, false);
        host = host.toLowerCase();
        static const char* const hosts[] = { "youtube.com", "www.youtube.com", "m.youtube.com",
                                             "music.youtube.com", "youtu.be" };
        for (auto* h : hosts)
            if (host == h)
                return true;
        return false;
    }

    juce::Array<juce::File> scanOutputDir()
    {
        juce::Array<juce::File> out;
        auto dir = outputDir();
        if (! dir.isDirectory())
            return out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*", juce::File::FollowSymlinks::no))
            if (isAudioFile (f))
                out.add (f);
        std::sort (out.begin(), out.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getLastModificationTime() > b.getLastModificationTime(); });
        return out;
    }
}
