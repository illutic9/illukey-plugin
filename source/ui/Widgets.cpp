#include "Widgets.h"
#include "../core/FileTags.h"

namespace illukey
{
    PixelButton::PixelButton (const juce::String& label, bool primaryStyle)
        : juce::Button (label), primary (primaryStyle)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void PixelButton::setIcon (const juce::Image* img, int scale)
    {
        icon = img;
        iconScale = scale;
        repaint();
    }

    void PixelButton::paintButton (juce::Graphics& g, bool isHover, bool isDown)
    {
        const bool en = isEnabled();
        px::drawPixelButton (g, getLocalBounds(), isDown, isHover, en, primary, danger);

        auto content = getLocalBounds().withTrimmedBottom (3);
        if (isDown && en)
            content = content.translated (0, 2);

        juce::Colour textCol;
        if (! en)
            textCol = px::kDarkYel;
        else if (danger)
            textCol = isHover ? px::kBg : px::kRed;
        else if (primary)
            textCol = px::kBg;
        else
            textCol = isHover ? px::kBg : px::kYellow;

        auto text = getButtonText();
        const bool hasIcon = (icon != nullptr && icon->isValid());
        const int iconW = hasIcon ? icon->getWidth() * iconScale : 0;
        const int iconH = hasIcon ? icon->getHeight() * iconScale : 0;

        if (hasIcon && text.isEmpty())
        {
            if (iconScale <= 0)
            {
                auto dst = content.reduced (4, 3);
                const int side = juce::jmin (dst.getWidth(), dst.getHeight());
                auto sq = dst.withSizeKeepingCentre (side, side);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.drawImage (*icon, sq.toFloat(), juce::RectanglePlacement::centred);
            }
            else
            {
                px::drawSprite (g, *icon,
                                content.getCentreX() - iconW / 2,
                                content.getCentreY() - iconH / 2,
                                iconScale);
            }
            return;
        }

        auto font = useLogoFont ? px::fontLogo (fontSize) : px::fontVi (fontSize);
        g.setFont (font);
        g.setColour (textCol);

        if (hasIcon)
        {
            const int gap = 5;
            const int textW = (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, text));
            const int totalW = iconW + gap + textW;
            const int startX = content.getCentreX() - totalW / 2;
            px::drawSprite (g, *icon, startX, content.getCentreY() - iconH / 2, iconScale);
            g.drawText (text, startX + iconW + gap, content.getY(), textW + 4, content.getHeight(),
                        juce::Justification::centredLeft, false);
        }
        else
        {
            g.drawText (text, content.reduced (4, 0), juce::Justification::centred, true);
        }
    }

    // =========================================================================

    PixelUrlInput::PixelUrlInput()
    {
        editor.setMultiLine (false);
        editor.setReturnKeyStartsNewLine (false);
        editor.setScrollbarsShown (false);
        editor.setFont (px::fontVi (18.0f));
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        editor.setColour (juce::TextEditor::outlineColourId,    juce::Colours::transparentBlack);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        editor.setColour (juce::TextEditor::textColourId,       px::kLightYel);
        editor.setColour (juce::TextEditor::highlightColourId,  px::kDarkYel);
        editor.setColour (juce::TextEditor::highlightedTextColourId, px::kBg);
        editor.setColour (juce::CaretComponent::caretColourId,  px::kYellow);
        editor.setTextToShowWhenEmpty (U8 ("Dán link YouTube vào đây..."), px::kDarkYel);
        editor.onReturnKey = [this]()
        {
            if (onReturn)
                onReturn();
        };
        addAndMakeVisible (editor);
    }

    void PixelUrlInput::setText (const juce::String& s)
    {
        editor.setText (s, juce::dontSendNotification);
    }

    void PixelUrlInput::paint (juce::Graphics& g)
    {
        const bool focused = editor.hasKeyboardFocus (true);
        px::drawSteppedBox (g, getLocalBounds(),
                            px::kSurface,
                            focused ? px::kLightYel : px::kYellow,
                            px::kBg,
                            2);
        // Mũi tên RPG ">" đầu ô nhập
        g.setFont (px::fontLogo (9.0f));
        g.setColour (focused ? px::kWhite : px::kYellow);
        g.drawText (">", 8, 0, 14, getHeight(), juce::Justification::centredLeft, false);
    }

    void PixelUrlInput::resized()
    {
        editor.setBounds (getLocalBounds().withTrimmedLeft (20).reduced (4, 4));
    }

    // =========================================================================

    PixelFormatToggle::PixelFormatToggle()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void PixelFormatToggle::setFormat (const juce::String& fmt)
    {
        if (fmt == "mp3" || fmt == "wav")
        {
            format = fmt;
            repaint();
        }
    }

    void PixelFormatToggle::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        px::drawSteppedBox (g, r, px::kBg, px::kYellow, juce::Colours::transparentBlack, 2);

        auto inner = r.reduced (3);
        auto left  = inner.removeFromLeft (inner.getWidth() / 2);
        auto right = inner;

        const bool isMp3 = (format == "mp3");

        auto drawTab = [&] (juce::Rectangle<int> b, const juce::String& txt, bool active)
        {
            g.setColour (active ? px::kYellow : px::kSurface);
            g.fillRect (b);
            g.setFont (px::fontLogo (8.0f));
            g.setColour (active ? px::kBg : px::kDarkYel);
            g.drawText (txt, b, juce::Justification::centred, false);
        };

        drawTab (left,  "MP3", isMp3);
        drawTab (right, "WAV", ! isMp3);
    }

    void PixelFormatToggle::mouseDown (const juce::MouseEvent& e)
    {
        auto next = (e.x < getWidth() / 2) ? juce::String ("mp3") : juce::String ("wav");
        if (next != format)
        {
            format = next;
            repaint();
            if (onChange)
                onChange (format);
        }
    }

    // =========================================================================

    HpProgressBar::HpProgressBar()
    {
        setOpaque (false);
    }

    void HpProgressBar::setProgress (float p, bool busy, bool error)
    {
        progress = p;
        isBusy = busy;
        isError = error;
        repaint();
    }

    void HpProgressBar::tick()
    {
        if (isBusy && progress < 0.0f)
        {
            marquee = (marquee + 1) % 24;
            repaint();
        }
    }

    void HpProgressBar::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();

        // Nhãn "HP" bên trái
        auto labelArea = r.removeFromLeft (32);
        g.setFont (px::fontLogo (8.0f));
        g.setColour (isError ? px::kRed : px::kYellow);
        g.drawText ("HP", labelArea, juce::Justification::centredLeft, false);

        // Nhãn % bên phải
        auto pctArea = r.removeFromRight (44);
        juce::String pctText = isError ? "ERR"
                             : (isBusy && progress < 0.0f) ? "..."
                             : juce::String (juce::jlimit (0, 100, (int) std::round (progress * 100.0f))) + "%";
        g.setFont (px::fontLogo (8.0f));
        g.setColour (isError ? px::kRed : px::kLightYel);
        g.drawText (pctText, pctArea, juce::Justification::centredRight, false);

        // Khung thanh máu
        px::drawSteppedBox (g, r, px::kBg, isError ? px::kRed : px::kYellow, juce::Colours::transparentBlack, 2);

        auto inner = r.reduced (4, 4);
        const int segCount = 24;
        const int gap = 2;
        const int segW = juce::jmax (2, (inner.getWidth() - gap * (segCount - 1)) / segCount);

        int filled = (progress >= 0.0f) ? (int) std::round (juce::jlimit (0.0f, 1.0f, progress) * segCount) : 0;

        for (int i = 0; i < segCount; ++i)
        {
            const int sx = inner.getX() + i * (segW + gap);
            if (sx + segW > inner.getRight())
                break;

            bool lit = false;
            if (isError)
                lit = (i < 4);
            else if (isBusy && progress < 0.0f)
                lit = (i >= marquee && i < marquee + 4) || (marquee + 4 > segCount && i < (marquee + 4) % segCount);
            else
                lit = (i < filled);

            if (lit)
            {
                g.setColour (isError ? px::kRed : px::kYellow);
                g.fillRect (sx, inner.getY(), segW, inner.getHeight());
                g.setColour (isError ? px::kRed : px::kLightYel);
                g.fillRect (sx, inner.getY(), segW, 2);
            }
            else
            {
                g.setColour (px::kSurface);
                g.fillRect (sx, inner.getY(), segW, inner.getHeight());
            }
        }
    }
}
