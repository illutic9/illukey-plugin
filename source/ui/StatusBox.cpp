#include "StatusBox.h"
#include "PixelGfx.h"

namespace illukey
{
    StatusDialogueBox::StatusDialogueBox()
    {
        setOpaque (false);
    }

    void StatusDialogueBox::setMessage (const juce::String& text, StatusKind k, int serial)
    {
        if (serial == lastSerial && text == fullText && k == kind)
            return;
        fullText = text;
        kind = k;
        lastSerial = serial;
        revealedChars = 0;
        repaint();
    }

    void StatusDialogueBox::tick()
    {
        ++blinkTick;
        const int total = fullText.length();
        if (revealedChars < total)
        {
            // Hiện 2 ký tự mỗi tick (~20 ký tự/giây) cho mượt mà vẫn rõ kiểu typewriter
            revealedChars = juce::jmin (total, revealedChars + 2);
            repaint();
        }
        else if (blinkTick % 5 == 0)
        {
            repaint();
        }
    }

    void StatusDialogueBox::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        const bool isErr = (kind == StatusKind::error);
        const bool isOk  = (kind == StatusKind::success);

        px::drawSteppedBox (g, r, px::kSurface,
                            isErr ? px::kRed : (isOk ? px::kLightYel : px::kYellow),
                            px::kBg, 2);

        auto textArea = r.reduced (10, 6).withTrimmedRight (14);
        auto shown = fullText.substring (0, revealedChars);

        g.setFont (px::fontVi (18.0f));
        g.setColour (isErr ? px::kRed : (isOk ? px::kWhite : px::kLightYel));
        g.drawFittedText (shown, textArea, juce::Justification::topLeft, 2, 1.0f);

        // Con trỏ tam giác pixel nhấp nháy ở góc phải dưới khi đã chạy xong chữ
        if (revealedChars >= fullText.length() && ((blinkTick / 5) % 2 == 0))
        {
            const int cx = r.getRight() - 14;
            const int cy = r.getBottom() - 12;
            g.setColour (isErr ? px::kRed : px::kYellow);
            g.fillRect (cx,     cy,     8, 2);
            g.fillRect (cx + 2, cy + 2, 4, 2);
            g.fillRect (cx + 3, cy + 4, 2, 2);
        }
    }
}
