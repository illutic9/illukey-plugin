#include "Inventory.h"
#include "PixelGfx.h"

namespace illukey
{
    InventoryList::InventoryList()
    {
        setOpaque (false);
    }

    void InventoryList::setFiles (const juce::Array<juce::File>& newFiles)
    {
        // Bảo toàn các file đang chọn nếu còn trong danh sách
        auto prevSel = getSelectedFiles();
        auto prevCur = getCurrentFile();

        files = newFiles;
        selectedRows.clear();
        currentRow = -1;

        for (int i = 0; i < files.size(); ++i)
        {
            if (prevSel.contains (files[i]))
                selectedRows.addRange ({ i, i + 1 });
            if (prevCur.exists() && files[i] == prevCur)
                currentRow = i;
        }
        if (currentRow < 0 && ! selectedRows.isEmpty())
            currentRow = selectedRows[0];

        clampScroll();
        repaint();
    }

    void InventoryList::setDragHovering (bool hovering)
    {
        if (dragHover != hovering)
        {
            dragHover = hovering;
            repaint();
        }
    }

    void InventoryList::tick()
    {
        if (dragHover || files.isEmpty())
        {
            animPhase = (animPhase + 1) % 20;
            repaint();
        }
    }

    juce::Array<juce::File> InventoryList::getSelectedFiles() const
    {
        juce::Array<juce::File> out;
        for (int i = 0; i < files.size(); ++i)
            if (selectedRows.contains (i))
                out.add (files[i]);
        return out;
    }

    juce::File InventoryList::getCurrentFile() const
    {
        if (currentRow >= 0 && currentRow < files.size())
            return files[currentRow];
        return {};
    }

    int InventoryList::rowAtY (int y) const
    {
        const int listTop = kHeaderH + 4;
        if (y < listTop || y >= getHeight() - 4)
            return -1;
        const int idx = (y - listTop + scrollY) / kRowH;
        return (idx >= 0 && idx < files.size()) ? idx : -1;
    }

    int InventoryList::maxScroll() const
    {
        const int viewH = juce::jmax (1, getHeight() - kHeaderH - 8);
        const int contentH = files.size() * kRowH;
        return juce::jmax (0, contentH - viewH);
    }

    void InventoryList::clampScroll()
    {
        scrollY = juce::jlimit (0, maxScroll(), scrollY);
    }

    void InventoryList::emitSelection()
    {
        if (onSelectionChanged)
            onSelectionChanged (getSelectedFiles(), getCurrentFile());
    }

    void InventoryList::drawBadge (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool filled)
    {
        g.setColour (filled ? px::kYellow : px::kBg);
        g.fillRect (r);
        g.setColour (filled ? px::kDarkYel : px::kDarkYel);
        g.drawRect (r, 1);
        if (filled)
        {
            g.setColour (px::kLightYel);
            g.fillRect (r.getX() + 1, r.getY() + 1, r.getWidth() - 2, 1);
        }
        g.setFont (px::fontLogo (7.0f));
        g.setColour (filled ? px::kBg : px::kDarkYel);
        g.drawText (text, r, juce::Justification::centred, false);
    }

    void InventoryList::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        px::drawSteppedBox (g, r, px::kSurface, dragHover ? px::kWhite : px::kYellow, px::kBg, 2);

        // Thanh tiêu đề túi đồ
        auto hdr = r.reduced (2).removeFromTop (kHeaderH);
        g.setColour (px::kBg);
        g.fillRect (hdr);
        g.setColour (px::kDarkYel);
        g.fillRect (hdr.getX(), hdr.getBottom() - 2, hdr.getWidth(), 2);

        g.setFont (px::fontVi (16.0f));
        g.setColour (px::kYellow);
        auto title = U8 ("TÚI ĐỒ (") + juce::String (files.size()) + U8 (")  — KÉO RA PLAYLIST / THẢ FILE VÀO");
        g.drawText (title, hdr.reduced (8, 0), juce::Justification::centredLeft, true);

        if (! selectedRows.isEmpty())
        {
            g.setFont (px::fontLogo (7.0f));
            g.setColour (px::kLightYel);
            g.drawText ("SEL:" + juce::String (selectedRows.size()), hdr.reduced (8, 0),
                        juce::Justification::centredRight, false);
        }

        auto listArea = r.reduced (4).withTrimmedTop (kHeaderH);

        // Khi trống: vẽ vùng thả file nhấp nháy
        if (files.isEmpty())
        {
            auto dz = listArea.reduced (14, 12);
            const bool blink = (animPhase / 5) % 2 == 0;
            px::drawDashedPixelBox (g, dz, blink ? px::kYellow : px::kDarkYel, 8, 4, 2, animPhase);

            g.setFont (px::fontVi (24.0f));
            g.setColour (blink ? px::kLightYel : px::kYellow);
            g.drawText (U8 ("THẢ FILE VÀO ĐÂY"), dz.withTrimmedBottom (24), juce::Justification::centred, false);

            g.setFont (px::fontVi (15.0f));
            g.setColour (px::kDarkYel);
            g.drawText (U8 ("mp3, wav, flac, m4a, aac, ogg, aiff hoặc cả thư mục"),
                        dz.withTrimmedTop (28), juce::Justification::centred, false);
            return;
        }

        // Vẽ từng dòng file
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (listArea);

            const bool hasScroll = maxScroll() > 0;
            const int rowW = listArea.getWidth() - (hasScroll ? 10 : 0);

            for (int i = 0; i < files.size(); ++i)
            {
                const int y = listArea.getY() + i * kRowH - scrollY;
                if (y + kRowH < listArea.getY() || y > listArea.getBottom())
                    continue;

                auto rowRect = juce::Rectangle<int> (listArea.getX(), y, rowW, kRowH - 2);
                const bool isSel = selectedRows.contains (i);
                const bool isCur = (i == currentRow);

                if (isSel)
                {
                    g.setColour (px::kDarkYel);
                    g.fillRect (rowRect);
                    if (isCur)
                    {
                        g.setColour (px::kYellow);
                        g.drawRect (rowRect, 1);
                    }
                }
                else if (i % 2 == 1)
                {
                    g.setColour (px::kBg);
                    g.fillRect (rowRect);
                }

                // Mũi tên chỉ mục đang chọn
                if (isCur)
                {
                    g.setFont (px::fontLogo (8.0f));
                    g.setColour (px::kWhite);
                    g.drawText (">", rowRect.getX() + 4, rowRect.getY(), 12, rowRect.getHeight(),
                                juce::Justification::centredLeft, false);
                }

                // Badge KEY & BPM bên phải
                auto rightArea = rowRect.reduced (4, 3);
                auto keyRect = rightArea.removeFromRight (44);
                rightArea.removeFromRight (4);
                auto bpmRect = rightArea.removeFromRight (64);
                rightArea.removeFromRight (6);

                auto tag = readTag (files[i]);
                if (tag.has_value())
                {
                    drawBadge (g, bpmRect, juce::String (tag->bpm) + "BPM", true);
                    drawBadge (g, keyRect, tag->key, true);
                }
                else
                {
                    drawBadge (g, bpmRect, "---", false);
                    drawBadge (g, keyRect, "--", false);
                }

                // Tên file (bỏ đuôi tag để gọn hơn nhưng vẫn giữ tên rõ ràng)
                auto nameRect = rightArea.withTrimmedLeft (16);
                g.setFont (px::fontVi (17.0f));
                g.setColour (isSel ? px::kBg : px::kLightYel);
                g.drawText (files[i].getFileName(), nameRect, juce::Justification::centredLeft, true);
            }

            // Thanh cuộn pixel
            if (hasScroll)
            {
                auto track = juce::Rectangle<int> (listArea.getRight() - 8, listArea.getY() + 2,
                                                   6, listArea.getHeight() - 4);
                g.setColour (px::kBg);
                g.fillRect (track);

                const int totalH = files.size() * kRowH;
                const int thumbH = juce::jmax (18, (track.getHeight() * listArea.getHeight()) / juce::jmax (1, totalH));
                const int thumbY = track.getY() + ((track.getHeight() - thumbH) * scrollY) / juce::jmax (1, maxScroll());
                g.setColour (px::kYellow);
                g.fillRect (track.getX(), thumbY, track.getWidth(), thumbH);
            }
        }

        // Lớp phủ vùng thả khi đang kéo file từ ngoài vào plugin
        if (dragHover)
        {
            g.setColour (px::kBg.withAlpha (0.88f));
            g.fillRect (listArea);
            auto dz = listArea.reduced (10, 10);
            px::drawDashedPixelBox (g, dz, px::kYellow, 8, 4, 2, animPhase);
            g.setFont (px::fontVi (26.0f));
            g.setColour (px::kWhite);
            g.drawText (U8 ("THẢ FILE VÀO ĐÂY"), dz, juce::Justification::centred, false);
        }
    }

    void InventoryList::resized()
    {
        clampScroll();
    }

    void InventoryList::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        scrollY -= (int) std::round (wheel.deltaY * 60.0f);
        clampScroll();
        repaint();
    }

    void InventoryList::mouseDown (const juce::MouseEvent& e)
    {
        const int row = rowAtY (e.y);
        dragArmed = false;
        externalDragFired = false;

        if (row < 0)
        {
            selectedRows.clear();
            currentRow = -1;
            repaint();
            emitSelection();
            return;
        }

        const bool cmdOrCtrl = e.mods.isCommandDown() || e.mods.isCtrlDown();
        const bool shift     = e.mods.isShiftDown();

        if (shift && anchorRow >= 0)
        {
            int lo = juce::jmin (anchorRow, row);
            int hi = juce::jmax (anchorRow, row);
            if (! cmdOrCtrl)
                selectedRows.clear();
            selectedRows.addRange ({ lo, hi + 1 });
            currentRow = row;
        }
        else if (cmdOrCtrl)
        {
            if (selectedRows.contains (row))
                selectedRows.removeRange ({ row, row + 1 });
            else
                selectedRows.addRange ({ row, row + 1 });
            currentRow = row;
            anchorRow = row;
        }
        else
        {
            // Nếu bấm vào 1 dòng đã nằm trong vùng chọn nhiều, giữ nguyên chọn để kéo cả nhóm ra DAW
            if (! selectedRows.contains (row))
            {
                selectedRows.clear();
                selectedRows.addRange ({ row, row + 1 });
            }
            currentRow = row;
            anchorRow = row;
        }

        dragArmed = true;
        dragStartPos = e.getPosition();
        repaint();
        emitSelection();
        if (onRowClicked)
            onRowClicked (files[row]);
    }

    void InventoryList::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragArmed || externalDragFired)
            return;

        if (e.getPosition().getDistanceFrom (dragStartPos) < 6)
            return;

        auto sel = getSelectedFiles();
        juce::StringArray paths;
        for (const auto& f : sel)
            if (f.existsAsFile())
                paths.add (f.getFullPathName());

        if (paths.isEmpty())
            return;

        externalDragFired = true;
        dragArmed = false;

        if (onExternalDragStarted)
            onExternalDragStarted (paths.size());

        // Kéo ra Playlist/Browser của DAW (canMove = false -> luôn COPY, không làm mất file trong YT2FL).
        // Gọi qua callAsync để tách khỏi stack mouseDrag (tránh xung đột OLE DoDragDrop trên FL Studio Windows).
        juce::Component::SafePointer<InventoryList> safeThis (this);
        juce::MessageManager::callAsync ([safeThis, paths]()
        {
            if (auto* self = safeThis.getComponent())
                juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, self);
        });
    }

    void InventoryList::mouseUp (const juce::MouseEvent& e)
    {
        // Nếu bấm lên dòng đã chọn mà không kéo -> thu gọn chọn về đúng dòng đó
        if (dragArmed && ! externalDragFired
            && ! e.mods.isCommandDown() && ! e.mods.isCtrlDown() && ! e.mods.isShiftDown())
        {
            const int row = rowAtY (e.y);
            if (row >= 0 && selectedRows.size() > 1)
            {
                selectedRows.clear();
                selectedRows.addRange ({ row, row + 1 });
                currentRow = row;
                repaint();
                emitSelection();
            }
        }
        dragArmed = false;
        externalDragFired = false;
    }
}
