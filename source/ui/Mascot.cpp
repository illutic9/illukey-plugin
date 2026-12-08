#include "Mascot.h"
#include "PixelGfx.h"
#include <vector>

namespace illukey
{
    namespace
    {
        using px::makeSprite;

        // =====================================================================
        // MASCOT 20x20: Sinh vật tròn màu vàng đeo tai nghe (100% original)
        // K = #0B0B0B, D = #1A1A1A, Y = #FFD21F, B = #B38F00,
        // L = #FFF1A8, W = #FFFFFF, R = #E63946, . = trong suốt
        // =====================================================================

        // --- IDLE (6 frames: thở nhẹ + chớp mắt ở frame 4) ---
        std::vector<juce::Image> buildIdleFrames()
        {
            static const char* const f0[20] = {
                "....................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYKKYYYYKKYKDYK",
                ".KYDKYYKWYYYYKWYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYBYYBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                "..B.KYYYYYYYYYYK.B..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "...................."
            };
            static const char* const f1[20] = {
                "....................",
                "....................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYKKYYYYKKYKDYK",
                ".KYDKYYKWYYYYKWYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYBBBBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "...................."
            };
            // Chớp mắt
            static const char* const fBlink[20] = {
                "....................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYKKYYYYKKYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYBYYBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                "..B.KYYYYYYYYYYK.B..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "...................."
            };
            return {
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f1),
                makeSprite (20, 20, f1),
                makeSprite (20, 20, fBlink),
                makeSprite (20, 20, f0)
            };
        }

        // --- DOWNLOADING (6 frames: chạy / nhảy tung tăng kèm vệt tốc độ) ---
        std::vector<juce::Image> buildDownloadFrames()
        {
            static const char* const f0[20] = {
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYKKYYYYKKKDYK",
                ".KYDKYYYKWYYYYKWKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYYBBBBYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                "Y....KYYBBBBYYK.....",
                "LY....KKBBBBKK......",
                "....KYYK....KYYK....",
                "....KBBK.....KK.....",
                ".....KK.............",
                "....................",
                "....................",
                "...................."
            };
            static const char* const f1[20] = {
                "....................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYKKYYYYKKKDYK",
                ".KYDKYYYKWYYYYKWKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYYBBBBYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".Y...KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".......KYYKYYK......",
                ".......KBBKBBK......",
                "........KK.KK.......",
                "....................",
                "...................."
            };
            static const char* const f2[20] = {
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYKKYYYYKKKDYK",
                ".KYDKYYYKWYYYYKWKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYYBBBBYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                "LY...KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".....KK....KYYK.....",
                "...........KBBK.....",
                "............KK......",
                "....................",
                "....................",
                "...................."
            };
            return {
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f1),
                makeSprite (20, 20, f2),
                makeSprite (20, 20, f1),
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f2)
            };
        }

        // --- ANALYZING (6 frames: xoay tròn 360° kèm đốm sáng/nốt nhạc nhỏ) ---
        std::vector<juce::Image> buildAnalyzeFrames()
        {
            // Mặt trước
            static const char* const fFront[20] = {
                "...............W....",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYKKYYYYKKYKDYK",
                ".KYDKYYKWYYYYKWYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYBYYBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "....................",
                "...................."
            };
            // Nghiêng phải
            static const char* const fRight[20] = {
                "................L...",
                ".......BBBBBB...Y...",
                ".....BBYYYYYYBB.....",
                "....BYYKKKKKKYYB....",
                "...BYKKYYYYYYKKYB...",
                "...BKKYLLYYYYYKKB...",
                "...KKDKYYYYYYYYKB...",
                "...KYDKYYYYYYKKYB...",
                "...KYDKYYYYYYKWYB...",
                "...KYDKYYYYYYYYYB...",
                "...KKDKYYYYYBBYYB...",
                "....BKKYYYYYYYYKB...",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".......KYYYYK.......",
                ".......KBBBBK.......",
                "........KKKK........",
                "....................",
                "....................",
                "...................."
            };
            // Quay lưng
            static const char* const fBack[20] = {
                "..W.................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYYYYYYYYYKKB..",
                ".KKDKYYYYYYYYYYYKDKK",
                ".KYDKYYBBBBBBYYYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KKDKYYYYYYYYYYYKDKK",
                "..BKKYYBBBBBBYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "....................",
                "...................."
            };
            // Nghiêng trái
            static const char* const fLeft[20] = {
                "...L................",
                "...Y...BBBBBB.......",
                ".....BBYYYYYYBB.....",
                "....BYYKKKKKKYYB....",
                "...BYKKYYYYYYKKYB...",
                "...BKKYYYYYLLYYKB...",
                "...BKYYYYYYYYKDKK...",
                "...BYKKYYYYYYKDYK...",
                "...BYWKYYYYYYKDYK...",
                "...BYYYYYYYYYKDYK...",
                "...BYYBBYYYYYKDKK...",
                "...BKYYYYYYYYKKB....",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".......KYYYYK.......",
                ".......KBBBBK.......",
                "........KKKK........",
                "....................",
                "....................",
                "...................."
            };
            return {
                makeSprite (20, 20, fFront),
                makeSprite (20, 20, fRight),
                makeSprite (20, 20, fBack),
                makeSprite (20, 20, fLeft),
                makeSprite (20, 20, fFront),
                makeSprite (20, 20, fRight)
            };
        }

        // --- HAPPY (6 frames: nhảy mừng, mắt cười ^ ^, lấp lánh vàng-trắng) ---
        std::vector<juce::Image> buildHappyFrames()
        {
            static const char* const fUp[20] = {
                ".W....BBBBBBBB....W.",
                "..L.BBYYYYYYYYBB.L..",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYKYYYYYKYYKDYK",
                ".KYDKYK.KYYYK.KYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYBYYYYBYYKDYK",
                ".KKDKYYYYBBBBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".....KYYK..KYYK.....",
                "......KK....KK......",
                "....................",
                "....................",
                "....................",
                "...................."
            };
            static const char* const fDown[20] = {
                "....................",
                "..W..............W..",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB....",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYLLYYYYYYKKB..",
                ".KKDKYLLYYYYYYYYKDKK",
                ".KYDKYYKYYYYYKYYKDYK",
                ".KYDKYK.KYYYK.KYKDYK",
                ".KYDKYYYYYYYYYYYKDYK",
                ".KYDKYYYBYYYYBYYKDYK",
                ".KKDKYYYYBBBBYYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "...................."
            };
            return {
                makeSprite (20, 20, fUp),
                makeSprite (20, 20, fUp),
                makeSprite (20, 20, fDown),
                makeSprite (20, 20, fUp),
                makeSprite (20, 20, fUp),
                makeSprite (20, 20, fDown)
            };
        }

        // --- ERROR (4 frames: buồn, mắt X đỏ, giọt mồ hôi đỏ) ---
        std::vector<juce::Image> buildErrorFrames()
        {
            static const char* const f0[20] = {
                "....................",
                ".................R..",
                "......BBBBBBBB..RRR.",
                "....BBYYYYYYYYBB.R..",
                "...BYYKKKKKKKKYYB...",
                "..BYKKYYYYYYYYKKYB..",
                "..BKKYYYYYYYYYYKKB..",
                ".KKDKYYYYYYYYYYYKDKK",
                ".KYDKYR.RYYYR.RYKDYK",
                ".KYDKYYRYYYYYRYKKDYK",
                ".KYDKYR.RYYYR.RYKDYK",
                ".KYDKYYYYBBBBYYYKDYK",
                ".KKDKYYYBYYYYBYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                "......KYY..YYK......",
                "......KBB..BBK......",
                ".......KK..KK.......",
                "...................."
            };
            static const char* const f1[20] = {
                "....................",
                "....................",
                "......BBBBBBBB......",
                "....BBYYYYYYYYBB.R..",
                "...BYYKKKKKKKKYYBRRR",
                "..BYKKYYYYYYYYKKYBR.",
                "..BKKYYYYYYYYYYKKB..",
                ".KKDKYYYYYYYYYYYKDKK",
                ".KYDKYR.RYYYR.RYKDYK",
                ".KYDKYYRYYYYYRYKKDYK",
                ".KYDKYR.RYYYR.RYKDYK",
                ".KYDKYYYYBBBBYYYKDYK",
                ".KKDKYYYBYYYYBYYKDKK",
                "..BKKYYYYYYYYYYKKB..",
                ".....KYYBBBBYYK.....",
                "......KKBBBBKK......",
                ".....KYY....YYK.....",
                ".....KBB....BBK.....",
                "......KK....KK......",
                "...................."
            };
            return {
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f1),
                makeSprite (20, 20, f0),
                makeSprite (20, 20, f1)
            };
        }

        // Giải phóng toàn bộ sprite mascot trước khi VST3 DLL unload trên Windows
        struct MascotCache final : private juce::DeletedAtShutdown
        {
            std::vector<juce::Image> idle        = buildIdleFrames();
            std::vector<juce::Image> downloading = buildDownloadFrames();
            std::vector<juce::Image> analyzing   = buildAnalyzeFrames();
            std::vector<juce::Image> happy       = buildHappyFrames();
            std::vector<juce::Image> error       = buildErrorFrames();

            ~MascotCache() override { clearSingletonInstance(); }

            JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL (MascotCache)
        };

        JUCE_IMPLEMENT_SINGLETON (MascotCache)

        const std::vector<juce::Image>& framesFor (MascotState s)
        {
            auto* c = MascotCache::getInstance();
            switch (s)
            {
                case MascotState::idle:        return c->idle;
                case MascotState::downloading: return c->downloading;
                case MascotState::analyzing:   return c->analyzing;
                case MascotState::happy:       return c->happy;
                case MascotState::error:       return c->error;
            }
            return c->idle;
        }

        int ticksPerFrame (MascotState s)
        {
            switch (s)
            {
                case MascotState::idle:        return 4; // ~2.5 fps (thở êm)
                case MascotState::downloading: return 1; // ~10 fps (chạy nhanh)
                case MascotState::analyzing:   return 2; // ~5 fps (xoay tròn)
                case MascotState::happy:       return 2; // ~5 fps (nhảy mừng)
                case MascotState::error:       return 3; // ~3.3 fps (buồn)
            }
            return 3;
        }
    }

    MascotView::MascotView()
    {
        setOpaque (false);
    }

    void MascotView::setState (MascotState s)
    {
        if (state != s)
        {
            state = s;
            frame = 0;
            tickCounter = 0;
            repaint();
        }
    }

    void MascotView::tick()
    {
        ++tickCounter;
        if (tickCounter >= ticksPerFrame (state))
        {
            tickCounter = 0;
            auto& fs = framesFor (state);
            frame = (frame + 1) % (int) fs.size();
            repaint();
        }
    }

    void MascotView::paint (juce::Graphics& g)
    {
        auto& fs = framesFor (state);
        if (fs.empty())
            return;

        const auto& img = fs[(size_t) (frame % (int) fs.size())];
        const int scale = juce::jmax (1, juce::jmin (getWidth() / img.getWidth(),
                                                     getHeight() / img.getHeight()));
        const int drawW = img.getWidth() * scale;
        const int drawH = img.getHeight() * scale;
        const int x = (getWidth() - drawW) / 2;
        const int y = (getHeight() - drawH) / 2;

        px::drawSprite (g, img, x, y, scale);
    }
}
