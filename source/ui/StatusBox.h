#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../core/AppModel.h"

namespace illukey
{
    /** Hộp thoại trạng thái kiểu game RPG, chữ chạy từng ký tự (typewriter). */
    class StatusDialogueBox : public juce::Component
    {
    public:
        StatusDialogueBox();

        void setMessage (const juce::String& text, StatusKind kind, int serial);
        void tick();

        void paint (juce::Graphics& g) override;

    private:
        juce::String fullText;
        StatusKind kind = StatusKind::info;
        int lastSerial = -1;
        int revealedChars = 0;
        int blinkTick = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StatusDialogueBox)
    };
}
