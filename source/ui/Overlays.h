#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Widgets.h"

namespace illukey
{
    /** Hộp thoại xác nhận đổi tên kiểu RPG nằm ngay trong cửa sổ plugin
        (không dùng popup OS để tránh bị chìm sau cửa sổ always-on-top của FL Studio). */
    class ConfirmOverlay : public juce::Component
    {
    public:
        ConfirmOverlay();

        void ask (const juce::String& title, const juce::String& message, std::function<void()> onYes);
        void dismiss();

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        juce::Rectangle<int> boxBounds() const;

        juce::String titleText;
        juce::String bodyText;
        std::function<void()> onConfirm;

        PixelButton yesBtn;
        PixelButton noBtn;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfirmOverlay)
    };

    /** Cửa sổ Donate hiện ảnh donate_qr.png (nhúng từ BinaryData). */
    class DonateOverlay : public juce::Component
    {
    public:
        DonateOverlay();

        void show();
        void dismiss();

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        juce::Rectangle<int> boxBounds() const;

        juce::Image qrImage;
        PixelButton closeBtn;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonateOverlay)
    };
}
