#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../core/SimilarKey.h"
#include <array>

namespace illukey
{
    /** Tab CHUYỂN TÔNG ngay trong khung 640x480 của ILLUKEY:
        1) Tính khoảng cách semitone (+ cents) để đưa Sample A về cùng tông Sample B
        2) Hiển thị tông tương đương Trưởng <-> Thứ cho từng bên */
    class KeyShiftPanel : public juce::Component
    {
    public:
        KeyShiftPanel();

        void setSourceKey (const juce::String& key);
        void setTargetKey (const juce::String& key);

        std::function<void()> onClickSound;

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        struct KeyCell
        {
            juce::Rectangle<int> bounds;
            juce::String key;
        };

        void layoutCells();
        void drawKeyBox (juce::Graphics& g,
                         juce::Rectangle<int> box,
                         const juce::String& title,
                         const juce::String& selected,
                         const juce::String& equivKey,
                         const std::array<KeyCell, 24>& cells) const;

        juce::String sourceKey { "F#m" };
        juce::String targetKey { "Am" };

        juce::Rectangle<int> leftBox;
        juce::Rectangle<int> rightBox;
        juce::Rectangle<int> resultBox;
        juce::Rectangle<int> swapBtnRect;

        std::array<KeyCell, 24> leftCells;
        std::array<KeyCell, 24> rightCells;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyShiftPanel)
    };
}
