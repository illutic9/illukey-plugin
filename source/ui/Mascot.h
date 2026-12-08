#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace illukey
{
    enum class MascotState
    {
        idle,
        downloading,
        analyzing,
        happy,
        error
    };

    /** Nhân vật mascot pixel 100% tự thiết kế: sinh vật nhỏ tròn màu vàng đeo tai nghe studio.
        5 trạng thái × 4-6 frame, vẽ trên canvas 20×20 rồi phóng nguyên số nguyên lần (nearest-neighbor). */
    class MascotView : public juce::Component
    {
    public:
        MascotView();

        void setState (MascotState s);
        MascotState getState() const { return state; }

        /** Gọi từ timer của editor (~10 Hz) để chạy animation. */
        void tick();

        void paint (juce::Graphics& g) override;

    private:
        MascotState state = MascotState::idle;
        int frame = 0;
        int tickCounter = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MascotView)
    };
}
