#include "PixelGfx.h"

namespace illukey::px
{
    namespace
    {
        juce::Typeface::Ptr getPressStartTypeface()
        {
            static auto tf = juce::Typeface::createSystemTypefaceFor (
                IllukeyAssets::PressStart2PRegular_ttf,
                IllukeyAssets::PressStart2PRegular_ttfSize);
            return tf;
        }

        juce::Typeface::Ptr getVt323Typeface()
        {
            static auto tf = juce::Typeface::createSystemTypefaceFor (
                IllukeyAssets::VT323Regular_ttf,
                IllukeyAssets::VT323Regular_ttfSize);
            return tf;
        }

        juce::Colour paletteChar (char c)
        {
            switch (c)
            {
                case 'K': return kBg;
                case 'D': return kSurface;
                case 'Y': return kYellow;
                case 'B': return kDarkYel;
                case 'L': return kLightYel;
                case 'W': return kWhite;
                case 'R': return kRed;
                default:  return juce::Colours::transparentBlack;
            }
        }
    }

    juce::Font fontLogo (float size)
    {
        return juce::Font (juce::FontOptions (getPressStartTypeface()).withPointHeight (size));
    }

    juce::Font fontVi (float size)
    {
        return juce::Font (juce::FontOptions (getVt323Typeface()).withPointHeight (size));
    }

    void drawSteppedBox (juce::Graphics& g,
                         juce::Rectangle<int> r,
                         juce::Colour fill,
                         juce::Colour border,
                         juce::Colour innerHighlight,
                         int b)
    {
        if (r.getWidth() < b * 3 || r.getHeight() < b * 3)
            return;

        const int x = r.getX();
        const int y = r.getY();
        const int w = r.getWidth();
        const int h = r.getHeight();

        // Nền bên trong (cắt 4 góc 2px)
        g.setColour (fill);
        g.fillRect (x + b, y + b, w - 2 * b, h - 2 * b);

        // Highlight phía trên trong hộp (nếu có)
        if (! innerHighlight.isTransparent())
        {
            g.setColour (innerHighlight);
            g.fillRect (x + b, y + b, w - 2 * b, 2);
        }

        // 4 cạnh viền ngoài, cắt góc bậc thang (không vẽ ô b×b ở 4 góc)
        g.setColour (border);
        g.fillRect (x + b, y,         w - 2 * b, b); // top
        g.fillRect (x + b, y + h - b, w - 2 * b, b); // bottom
        g.fillRect (x,     y + b,     b, h - 2 * b); // left
        g.fillRect (x + w - b, y + b, b, h - 2 * b); // right

        // 4 điểm bậc thang góc trong
        g.fillRect (x + b,         y + b,         b, b);
        g.fillRect (x + w - 2 * b, y + b,         b, b);
        g.fillRect (x + b,         y + h - 2 * b, b, b);
        g.fillRect (x + w - 2 * b, y + h - 2 * b, b, b);
    }

    void drawPixelButton (juce::Graphics& g,
                          juce::Rectangle<int> r,
                          bool isDown,
                          bool isHover,
                          bool isEnabled,
                          bool primary,
                          bool danger)
    {
        const int depth = 3;
        auto face = r.withTrimmedBottom (depth);

        juce::Colour fill, border, shadow, hi;
        if (! isEnabled)
        {
            fill   = kBg;
            border = kDarkYel;
            shadow = kBg;
            hi     = juce::Colours::transparentBlack;
        }
        else if (danger)
        {
            fill   = isHover ? kRed : kSurface;
            border = kRed;
            shadow = kBg;
            hi     = kRed;
        }
        else if (primary)
        {
            fill   = isHover ? kLightYel : kYellow;
            border = kBg;
            shadow = kDarkYel;
            hi     = kWhite;
        }
        else
        {
            fill   = isHover ? kDarkYel : kSurface;
            border = isHover ? kLightYel : kYellow;
            shadow = kDarkYel;
            hi     = isHover ? kYellow : kDarkYel;
        }

        // Bóng dưới 3D pixel
        if (! isDown)
        {
            g.setColour (shadow);
            g.fillRect (face.getX() + 2, face.getBottom(), face.getWidth() - 4, depth);
            g.fillRect (face.getX(), face.getBottom() - 2, 2, depth);
            g.fillRect (face.getRight() - 2, face.getBottom() - 2, 2, depth);
        }

        // Lún xuống 2px khi bấm
        if (isDown && isEnabled)
            face = face.translated (0, 2);

        drawSteppedBox (g, face, fill, border, hi, 2);
    }

    void drawDashedPixelBox (juce::Graphics& g,
                             juce::Rectangle<int> r,
                             juce::Colour colour,
                             int dashLen,
                             int gapLen,
                             int thick,
                             int phase)
    {
        g.setColour (colour);
        const int period = dashLen + gapLen;
        const int p = ((phase % period) + period) % period;

        // Top & bottom
        for (int x = r.getX() - p; x < r.getRight(); x += period)
        {
            int x0 = juce::jmax (r.getX(), x);
            int x1 = juce::jmin (r.getRight(), x + dashLen);
            if (x1 > x0)
            {
                g.fillRect (x0, r.getY(), x1 - x0, thick);
                g.fillRect (x0, r.getBottom() - thick, x1 - x0, thick);
            }
        }
        // Left & right
        for (int y = r.getY() - p; y < r.getBottom(); y += period)
        {
            int y0 = juce::jmax (r.getY(), y);
            int y1 = juce::jmin (r.getBottom(), y + dashLen);
            if (y1 > y0)
            {
                g.fillRect (r.getX(), y0, thick, y1 - y0);
                g.fillRect (r.getRight() - thick, y0, thick, y1 - y0);
            }
        }
    }

    void drawSprite (juce::Graphics& g, const juce::Image& sprite, int x, int y, int scale)
    {
        if (! sprite.isValid() || scale <= 0)
            return;
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (sprite, x, y, sprite.getWidth() * scale, sprite.getHeight() * scale,
                     0, 0, sprite.getWidth(), sprite.getHeight());
    }

    juce::Image makeSprite (int w, int h, const char* const* rows)
    {
        juce::Image img (juce::Image::ARGB, w, h, true);
        for (int y = 0; y < h; ++y)
        {
            const char* row = rows[y];
            for (int x = 0; x < w && row[x] != '\0'; ++x)
            {
                auto col = paletteChar (row[x]);
                if (! col.isTransparent())
                    img.setPixelAt (x, y, col);
            }
        }
        return img;
    }

    const juce::Image& iconHeart()
    {
        static const char* const rows[9] = {
            ".KK...KK.",
            "KYYK.KYYK",
            "KLYYKYYYK",
            "KLYYYYYYK",
            "KYYYYYYBK",
            ".KYYYYBK.",
            "..KYYBK..",
            "...KBK...",
            "....K...."
        };
        static const juce::Image img = makeSprite (9, 9, rows);
        return img;
    }

    const juce::Image& iconInstagram()
    {
        // Icon Instagram gốc (gradient vàng-cam-hồng-tím + khung máy ảnh trắng) cho dễ nhận diện
        static const juce::Image img = []
        {
            const int s = 44; // 2x cho Retina, vẽ vào nút 22x22
            juce::Image im (juce::Image::ARGB, s, s, true);
            juce::Graphics g (im);

            juce::ColourGradient grad (juce::Colour (0xFFFEDA75), 0.0f, (float) s,
                                       juce::Colour (0xFF4F5BD5), (float) s, 0.0f, false);
            grad.addColour (0.35, juce::Colour (0xFFFA7E1E));
            grad.addColour (0.65, juce::Colour (0xFFD62976));
            g.setGradientFill (grad);
            g.fillRoundedRectangle (0.0f, 0.0f, (float) s, (float) s, s * 0.24f);

            g.setColour (juce::Colours::white);
            const float stroke = s * 0.08f;
            g.drawRoundedRectangle (s * 0.20f, s * 0.20f, s * 0.60f, s * 0.60f, s * 0.16f, stroke);
            g.drawEllipse (s * 0.35f, s * 0.35f, s * 0.30f, s * 0.30f, stroke);
            g.fillEllipse (s * 0.65f, s * 0.27f, s * 0.09f, s * 0.09f);
            return im;
        }();
        return img;
    }

    const juce::Image& iconCoin (int frame)
    {
        static const char* const f0[8] = {
            "..YYYY..",
            ".YLLYYB.",
            "YLWYYYBK",
            "YLWYYYBK",
            "YLYYYYBK",
            "YYYYYYBK",
            ".YBBBBK.",
            "..BBBB.."
        };
        static const char* const f1[8] = {
            "...YY...",
            "..YLYB..",
            ".YLWYBK.",
            ".YLWYBK.",
            ".YLYYBK.",
            ".YYYYBK.",
            "..YBBK..",
            "...BB..."
        };
        static const char* const f2[8] = {
            "...YY...",
            "...LY...",
            "...WY...",
            "...WY...",
            "...YY...",
            "...YB...",
            "...BB...",
            "...BB..."
        };
        static const juce::Image imgs[4] = {
            makeSprite (8, 8, f0),
            makeSprite (8, 8, f1),
            makeSprite (8, 8, f2),
            makeSprite (8, 8, f1)
        };
        return imgs[((frame % 4) + 4) % 4];
    }

    const juce::Image& iconSpeaker (bool on)
    {
        static const char* const onRows[9] = {
            "....YY...",
            "...YYY.Y.",
            ".YYYYY..Y",
            ".YLYYY.YY",
            ".YLYYY..Y",
            ".YYYYY.YY",
            ".YYYYY..Y",
            "...YYY.Y.",
            "....YY..."
        };
        static const char* const offRows[9] = {
            "....BB...",
            "...BBB...",
            ".BBBBB.B.",
            ".BBBBB..B",
            ".BBBBB.B.",
            ".BBBBB..B",
            ".BBBBB.B.",
            "...BBB...",
            "....BB..."
        };
        static const juce::Image imgOn  = makeSprite (9, 9, onRows);
        static const juce::Image imgOff = makeSprite (9, 9, offRows);
        return on ? imgOn : imgOff;
    }

    const juce::Image& iconFolder()
    {
        static const char* const rows[9] = {
            ".YYYY....",
            "YLLLYYYY.",
            "YYYYYYYYY",
            "YLLLLLLLY",
            "YYYYYYYYB",
            "YYYYYYYYB",
            "YYYYYYYYB",
            ".BBBBBBB.",
            "........."
        };
        static const juce::Image img = makeSprite (9, 9, rows);
        return img;
    }
}
