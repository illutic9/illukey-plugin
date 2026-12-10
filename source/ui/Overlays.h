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

    /** Hộp thoại Góp ý / Hỗ trợ khách hàng gửi thẳng về Netlify Forms trên illutic.com. */
    class FeedbackOverlay : public juce::Component
    {
    public:
        FeedbackOverlay();
        ~FeedbackOverlay() override;

        void show();
        void dismiss();

        std::function<void()> onClickSound;

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        juce::Rectangle<int> boxBounds() const;
        void setCategory (int idx);
        void submitFeedback();

        int categoryIdx = 0; // 0: Báo lỗi, 1: Góp ý, 2: Hỗ trợ
        bool sending = false;
        bool statusError = false;
        juce::String statusMsg;

        PixelButton catBugBtn;
        PixelButton catIdeaBtn;
        PixelButton catHelpBtn;

        juce::TextEditor contactInput;
        juce::TextEditor messageInput;

        PixelButton igBtn;
        PixelButton closeBtn;
        PixelButton sendBtn;

        class SendThread;
        std::unique_ptr<SendThread> sendThread;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FeedbackOverlay)
    };
}
