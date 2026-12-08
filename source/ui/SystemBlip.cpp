#include "SystemBlip.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <cstdint>
#include <cstring>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <mmsystem.h>
#endif

namespace illukey
{
    namespace
    {
        std::vector<uint8_t> buildSquareWav (const std::vector<std::pair<float, int>>& notes)
        {
            const uint32_t sr = 22050;
            std::vector<int16_t> samples;
            for (auto [freq, ms] : notes)
            {
                const int n = (int) ((sr * (uint32_t) ms) / 1000);
                for (int i = 0; i < n; ++i)
                {
                    float phase = (float (i) * freq) / float (sr);
                    float sq = (phase - std::floor (phase)) < 0.5f ? 1.0f : -1.0f;
                    float env = 1.0f - (float (i) / float (juce::jmax (1, n)));
                    samples.push_back ((int16_t) (sq * env * 6500.0f));
                }
            }

            const uint32_t dataBytes = (uint32_t) (samples.size() * sizeof (int16_t));
            const uint32_t fileBytes = 36 + dataBytes;
            std::vector<uint8_t> wav (44 + dataBytes);
            auto put32 = [&] (size_t off, uint32_t v) { std::memcpy (wav.data() + off, &v, 4); };
            auto put16 = [&] (size_t off, uint16_t v) { std::memcpy (wav.data() + off, &v, 2); };

            std::memcpy (wav.data() + 0,  "RIFF", 4);
            put32 (4, fileBytes);
            std::memcpy (wav.data() + 8,  "WAVE", 4);
            std::memcpy (wav.data() + 12, "fmt ", 4);
            put32 (16, 16);
            put16 (20, 1);         // PCM
            put16 (22, 1);         // mono
            put32 (24, sr);
            put32 (28, sr * 2);
            put16 (32, 2);
            put16 (34, 16);
            std::memcpy (wav.data() + 36, "data", 4);
            put32 (40, dataBytes);
            if (dataBytes > 0)
                std::memcpy (wav.data() + 44, samples.data(), dataBytes);
            return wav;
        }

        const std::vector<uint8_t>& wavFor (BlipKind kind)
        {
            static const auto clickWav   = buildSquareWav ({ { 780.0f, 35 } });
            static const auto successWav = buildSquareWav ({ { 587.3f, 55 }, { 880.0f, 95 } });
            static const auto errorWav   = buildSquareWav ({ { 310.0f, 70 }, { 210.0f, 110 } });
            switch (kind)
            {
                case BlipKind::click:   return clickWav;
                case BlipKind::success: return successWav;
                case BlipKind::error:   return errorWav;
            }
            return clickWav;
        }
    }

   #if JUCE_MAC
    void playMacWavData (const void* data, size_t size);
   #endif

    void playSystemBlip (BlipKind kind, bool enabled)
    {
        if (! enabled)
            return;

        const auto& wav = wavFor (kind);
       #if JUCE_WINDOWS
        PlaySoundA (reinterpret_cast<LPCSTR> (wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
       #elif JUCE_MAC
        playMacWavData (wav.data(), wav.size());
       #else
        juce::ignoreUnused (wav);
       #endif
    }
}
