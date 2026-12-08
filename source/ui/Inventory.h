#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../core/FileTags.h"

namespace illukey
{
    /** Danh sách file kiểu "túi đồ" (inventory) RPG:
        - Chọn nhiều file (Click, Shift+Click, Cmd/Ctrl+Click)
        - Mỗi dòng có badge BPM và badge KEY dạng chip vàng
        - Kéo file ra Playlist/Browser của DAW bằng DragAndDropContainer::performExternalDragDropOfFiles
        - Hiện khung viền đứt nét nhấp nháy "THẢ FILE VÀO ĐÂY" khi trống hoặc khi đang kéo file vào */
    class InventoryList : public juce::Component
    {
    public:
        InventoryList();

        void setFiles (const juce::Array<juce::File>& newFiles);
        void setDragHovering (bool hovering);
        void tick();

        juce::Array<juce::File> getSelectedFiles() const;
        juce::File getCurrentFile() const;

        std::function<void (const juce::Array<juce::File>&, const juce::File&)> onSelectionChanged;
        std::function<void (const juce::File&)> onRowClicked;
        std::function<void (int)> onExternalDragStarted;

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;

    private:
        static constexpr int kHeaderH = 22;
        static constexpr int kRowH    = 26;

        int rowAtY (int y) const;
        int maxScroll() const;
        void clampScroll();
        void emitSelection();
        void drawBadge (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool filled);

        juce::Array<juce::File> files;
        juce::SparseSet<int> selectedRows;
        int currentRow = -1;
        int anchorRow = -1;
        int scrollY = 0;

        bool dragHover = false;
        int animPhase = 0;

        bool dragArmed = false;
        bool externalDragFired = false;
        juce::Point<int> dragStartPos;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InventoryList)
    };
}
