#include "KeyShiftPanel.h"
#include "PixelGfx.h"
#include "../core/FileTags.h"

namespace illukey
{
    KeyShiftPanel::KeyShiftPanel()
    {
        setOpaque (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void KeyShiftPanel::setSourceKey (const juce::String& key)
    {
        int pc = 0;
        bool isMin = false;
        if (parseKeyName (key, pc, isMin))
        {
            sourceKey = formatKeyName (pc, isMin);
            repaint();
        }
    }

    void KeyShiftPanel::setTargetKey (const juce::String& key)
    {
        int pc = 0;
        bool isMin = false;
        if (parseKeyName (key, pc, isMin))
        {
            targetKey = formatKeyName (pc, isMin);
            repaint();
        }
    }

    void KeyShiftPanel::resized()
    {
        layoutCells();
    }

    void KeyShiftPanel::layoutCells()
    {
        auto area = getLocalBounds();
        const int topH = 186;
        auto topRow = area.removeFromTop (topH);
        const int gap = 10;
        const int halfW = (topRow.getWidth() - gap) / 2;

        leftBox  = topRow.removeFromLeft (halfW);
        topRow.removeFromLeft (gap);
        rightBox = topRow;

        area.removeFromTop (8);
        resultBox = area;

        auto fillGrid = [] (juce::Rectangle<int> box, std::array<KeyCell, 24>& cells)
        {
            auto inner = box.reduced (8, 6);
            inner.removeFromTop (22); // header
            const int cellGap = 3;
            const int cols = 6;
            const int cellW = (inner.getWidth() - cellGap * (cols - 1)) / cols;
            const int cellH = 22;

            // 12 tông Thứ (Minor): 2 hàng x 6 cột
            int yMin = inner.getY() + 14;
            for (int i = 0; i < 12; ++i)
            {
                int r = i / cols;
                int c = i % cols;
                cells[(size_t) i].key = formatKeyName (i, true);
                cells[(size_t) i].bounds = { inner.getX() + c * (cellW + cellGap),
                                             yMin + r * (cellH + cellGap),
                                             cellW, cellH };
            }

            // 12 tông Trưởng (Major): 2 hàng x 6 cột
            int yMaj = yMin + 2 * (cellH + cellGap) + 15;
            for (int i = 0; i < 12; ++i)
            {
                int r = i / cols;
                int c = i % cols;
                cells[(size_t) (12 + i)].key = formatKeyName (i, false);
                cells[(size_t) (12 + i)].bounds = { inner.getX() + c * (cellW + cellGap),
                                                    yMaj + r * (cellH + cellGap),
                                                    cellW, cellH };
            }
        };

        fillGrid (leftBox, leftCells);
        fillGrid (rightBox, rightCells);

        // Nút đảo chiều ⇄ nằm bên trái vùng kết quả
        swapBtnRect = juce::Rectangle<int> (resultBox.getX() + 80, resultBox.getCentreY() - 13, 34, 26);
    }

    void KeyShiftPanel::drawKeyBox (juce::Graphics& g,
                                    juce::Rectangle<int> box,
                                    const juce::String& title,
                                    const juce::String& selected,
                                    const juce::String& equivKey,
                                    const std::array<KeyCell, 24>& cells) const
    {
        px::drawSteppedBox (g, box, px::kSurface, px::kYellow, px::kBg, 2);

        auto inner = box.reduced (8, 6);
        auto hdr = inner.removeFromTop (20);

        g.setFont (px::fontVi (18.0f));
        g.setColour (px::kYellow);
        g.drawText (title, hdr, juce::Justification::centredLeft, false);

        g.setFont (px::fontLogo (10.0f));
        g.setColour (px::kWhite);
        g.drawText (selected, hdr, juce::Justification::centredRight, false);

        // Nhãn hàng Thứ / Trưởng
        g.setFont (px::fontVi (14.0f));
        g.setColour (px::kDarkYel);
        g.drawText (U8 ("Thứ (Minor)"), inner.getX(), inner.getY() + 1, 140, 14, juce::Justification::centredLeft, false);
        g.drawText (U8 ("Trưởng (Major)"), inner.getX(), cells[12].bounds.getY() - 14, 140, 14, juce::Justification::centredLeft, false);

        // 24 ô nút tông
        for (const auto& cell : cells)
        {
            const bool isSel = (cell.key == selected);
            g.setColour (isSel ? px::kYellow : px::kBg);
            g.fillRect (cell.bounds);
            g.setColour (isSel ? px::kWhite : px::kDarkYel);
            g.drawRect (cell.bounds, 1);

            g.setFont (px::fontLogo (7.0f));
            g.setColour (isSel ? px::kBg : px::kLightYel);
            g.drawText (cell.key, cell.bounds, juce::Justification::centred, false);
        }

        // Dòng tông tương đương ngay dưới bảng
        auto eqRect = box.reduced (8, 6).removeFromBottom (22);
        g.setColour (px::kBg);
        g.fillRect (eqRect);
        g.setColour (px::kDarkYel);
        g.drawRect (eqRect, 1);

        auto eqLabel = selected.endsWith ("m") ? U8 ("Trưởng tương đương:") : U8 ("Thứ tương đương:");
        g.setFont (px::fontVi (16.0f));
        g.setColour (px::kLightYel);
        g.drawText (eqLabel, eqRect.reduced (6, 0), juce::Justification::centredLeft, false);

        g.setFont (px::fontLogo (8.5f));
        g.setColour (px::kYellow);
        g.drawText (equivKey, eqRect.reduced (6, 0), juce::Justification::centredRight, false);
    }

    void KeyShiftPanel::paint (juce::Graphics& g)
    {
        auto conv = computeKeyConversion (sourceKey, targetKey);

        drawKeyBox (g, leftBox,  U8 ("SAMPLE A (GỐC)"),  sourceKey, conv.sourceRelative, leftCells);
        drawKeyBox (g, rightBox, U8 ("SAMPLE B (ĐÍCH)"), targetKey, conv.targetRelative, rightCells);

        // Khung kết quả phía dưới
        px::drawSteppedBox (g, resultBox, px::kBg, px::kYellow, px::kSurface, 2);

        // Cặp A [⇄] B bên trái
        auto aRect = juce::Rectangle<int> (resultBox.getX() + 14, resultBox.getCentreY() - 14, 58, 28);
        auto bRect = juce::Rectangle<int> (swapBtnRect.getRight() + 8, resultBox.getCentreY() - 14, 58, 28);

        for (auto& pair : { std::make_pair (aRect, sourceKey), std::make_pair (bRect, targetKey) })
        {
            g.setColour (px::kSurface);
            g.fillRect (pair.first);
            g.setColour (px::kDarkYel);
            g.drawRect (pair.first, 2);
            g.setFont (px::fontLogo (10.0f));
            g.setColour (px::kLightYel);
            g.drawText (pair.second, pair.first, juce::Justification::centred, false);
        }

        px::drawPixelButton (g, swapBtnRect, false, false, true, false, false);
        g.setFont (px::fontVi (18.0f));
        g.setColour (px::kYellow);
        g.drawText (U8 ("⇄"), swapBtnRect.withTrimmedBottom (2), juce::Justification::centred, false);

        // Kết quả Semitone + Cents bên phải
        auto infoArea = resultBox.reduced (12, 8).withTrimmedLeft (188);
        auto stText = (conv.semitones == 0)
                          ? juce::String ("0 SEMITONE")
                          : (formatSigned (conv.semitones) + " SEMITONE");

        auto topLine = infoArea.removeFromTop (30);
        g.setFont (px::fontLogo (16.0f));
        g.setColour (px::kDarkYel);
        g.drawText (stText, topLine.translated (2, 2), juce::Justification::centredLeft, false);
        g.setColour (px::kYellow);
        g.drawText (stText, topLine, juce::Justification::centredLeft, false);

        auto midLine = infoArea.removeFromTop (22);
        g.setFont (px::fontVi (18.0f));
        g.setColour (px::kLightYel);
        if (conv.semitones == 0)
        {
            g.drawText (U8 ("Đã cùng tông — không cần chỉnh Pitch"), midLine, juce::Justification::centredLeft, false);
        }
        else
        {
            auto detail = formatSigned (conv.cents) + " cents  " + U8 ("·")
                        + U8 ("  dịch ngược ") + formatSigned (conv.altSemitones) + " st";
            g.drawText (detail, midLine, juce::Justification::centredLeft, false);
        }

        if (conv.isRelative)
        {
            g.setFont (px::fontVi (15.0f));
            g.setColour (px::kDarkYel);
            auto note = "(" + targetKey + U8 (" tương đương ") + conv.targetRelative
                      + U8 (" → dịch ") + sourceKey + " " + formatSigned (conv.semitones)
                      + U8 (" st về ") + conv.resultingKey + ")";
            g.drawText (note, infoArea, juce::Justification::centredLeft, true);
        }
    }

    void KeyShiftPanel::mouseDown (const juce::MouseEvent& e)
    {
        auto pt = e.getPosition();

        if (swapBtnRect.contains (pt))
        {
            std::swap (sourceKey, targetKey);
            if (onClickSound) onClickSound();
            repaint();
            return;
        }

        for (const auto& c : leftCells)
        {
            if (c.bounds.contains (pt))
            {
                sourceKey = c.key;
                if (onClickSound) onClickSound();
                repaint();
                return;
            }
        }

        for (const auto& c : rightCells)
        {
            if (c.bounds.contains (pt))
            {
                targetKey = c.key;
                if (onClickSound) onClickSound();
                repaint();
                return;
            }
        }
    }
}
