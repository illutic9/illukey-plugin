#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace illukey
{
    inline constexpr std::array<const char*, 12> kNoteNames {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };

    struct KeyConversion
    {
        int semitones = 0;      // trong [-6, +6]
        int altSemitones = 0;   // hướng dịch ngược lại (+3 <-> -9)
        int cents = 0;          // semitones * 100
        juce::String sourceRelative;
        juce::String targetRelative;
        juce::String resultingKey;
        bool isRelative = false; // true nếu khác mode Trưởng/Thứ (quy đổi qua tông tương đương)
    };

    inline bool parseKeyName (const juce::String& key, int& pc, bool& isMinor)
    {
        auto k = key.trim();
        isMinor = k.endsWith ("m");
        auto root = isMinor ? k.dropLastCharacters (1) : k;
        for (int i = 0; i < 12; ++i)
        {
            if (root == kNoteNames[(size_t) i])
            {
                pc = i;
                return true;
            }
        }
        return false;
    }

    inline juce::String formatKeyName (int pc, bool isMinor)
    {
        int idx = ((pc % 12) + 12) % 12;
        return juce::String (kNoteNames[(size_t) idx]) + (isMinor ? "m" : "");
    }

    inline juce::String relativeKeyOf (const juce::String& key)
    {
        int pc = 0;
        bool isMinor = false;
        if (! parseKeyName (key, pc, isMinor))
            return {};
        return isMinor ? formatKeyName (pc + 3, false) : formatKeyName (pc - 3, true);
    }

    inline KeyConversion computeKeyConversion (const juce::String& srcKey, const juce::String& tgtKey)
    {
        KeyConversion out;
        int srcPc = 0, tgtPc = 0;
        bool srcMin = false, tgtMin = false;
        if (! parseKeyName (srcKey, srcPc, srcMin) || ! parseKeyName (tgtKey, tgtPc, tgtMin))
            return out;

        out.sourceRelative = relativeKeyOf (srcKey);
        out.targetRelative = relativeKeyOf (tgtKey);

        int goalPc = tgtPc;
        if (srcMin != tgtMin)
        {
            out.isRelative = true;
            bool dummyMin = false;
            parseKeyName (out.targetRelative, goalPc, dummyMin);
            out.resultingKey = out.targetRelative;
        }
        else
        {
            out.isRelative = false;
            out.resultingKey = tgtKey;
        }

        int d = ((goalPc - srcPc) % 12 + 12) % 12;
        if (d > 6)
            d -= 12;

        out.semitones = d;
        out.altSemitones = (d == 0) ? 0 : (d > 0 ? d - 12 : d + 12);
        out.cents = d * 100;
        return out;
    }

    inline juce::String formatSigned (int n)
    {
        return n > 0 ? ("+" + juce::String (n)) : juce::String (n);
    }
}
