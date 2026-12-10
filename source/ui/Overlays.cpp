#include "Overlays.h"
#include "PixelGfx.h"
#include "../core/FileTags.h"

namespace illukey
{
    ConfirmOverlay::ConfirmOverlay()
        : yesBtn (U8 ("TIẾP TỤC"), true),
          noBtn  (U8 ("HUỶ"), false)
    {
        setVisible (false);
        yesBtn.setFontSize (17.0f);
        noBtn.setFontSize (17.0f);

        yesBtn.onClick = [this]()
        {
            auto cb = std::move (onConfirm);
            dismiss();
            if (cb)
                cb();
        };
        noBtn.onClick = [this]() { dismiss(); };

        addAndMakeVisible (yesBtn);
        addAndMakeVisible (noBtn);
    }

    void ConfirmOverlay::ask (const juce::String& title, const juce::String& message, std::function<void()> onYes)
    {
        titleText = title;
        bodyText = message;
        onConfirm = std::move (onYes);
        setVisible (true);
        toFront (true);
        resized();
        repaint();
    }

    void ConfirmOverlay::dismiss()
    {
        onConfirm = nullptr;
        setVisible (false);
    }

    juce::Rectangle<int> ConfirmOverlay::boxBounds() const
    {
        return getLocalBounds().withSizeKeepingCentre (420, 176);
    }

    void ConfirmOverlay::paint (juce::Graphics& g)
    {
        g.setColour (px::kBg.withAlpha (0.82f));
        g.fillRect (getLocalBounds());

        auto box = boxBounds();
        px::drawSteppedBox (g, box, px::kSurface, px::kYellow, px::kLightYel, 3);

        auto inner = box.reduced (16, 12);
        auto titleArea = inner.removeFromTop (24);
        g.setFont (px::fontVi (22.0f));
        g.setColour (px::kYellow);
        g.drawText (titleText, titleArea, juce::Justification::centredLeft, false);

        g.setColour (px::kDarkYel);
        g.fillRect (inner.getX(), titleArea.getBottom() + 2, inner.getWidth(), 2);

        auto msgArea = inner.withTrimmedTop (10).withTrimmedBottom (42);
        g.setFont (px::fontVi (18.0f));
        g.setColour (px::kLightYel);
        g.drawFittedText (bodyText, msgArea, juce::Justification::topLeft, 3, 1.0f);
    }

    void ConfirmOverlay::resized()
    {
        auto box = boxBounds().reduced (16, 14);
        auto btnRow = box.removeFromBottom (32);
        yesBtn.setBounds (btnRow.removeFromRight (116));
        btnRow.removeFromRight (10);
        noBtn.setBounds (btnRow.removeFromRight (92));
    }

    void ConfirmOverlay::mouseDown (const juce::MouseEvent& e)
    {
        if (! boxBounds().contains (e.getPosition()))
            dismiss();
    }

    // =========================================================================

    DonateOverlay::DonateOverlay()
        : closeBtn (U8 ("ĐÓNG"), true)
    {
        setVisible (false);
        qrImage = juce::ImageCache::getFromMemory (IllukeyAssets::donate_qr_png,
                                                   IllukeyAssets::donate_qr_pngSize);
        closeBtn.setFontSize (17.0f);
        closeBtn.onClick = [this]() { dismiss(); };
        addAndMakeVisible (closeBtn);
    }

    void DonateOverlay::show()
    {
        setVisible (true);
        toFront (true);
        resized();
        repaint();
    }

    void DonateOverlay::dismiss()
    {
        setVisible (false);
    }

    juce::Rectangle<int> DonateOverlay::boxBounds() const
    {
        return getLocalBounds().withSizeKeepingCentre (330, 390);
    }

    void DonateOverlay::paint (juce::Graphics& g)
    {
        g.setColour (px::kBg.withAlpha (0.86f));
        g.fillRect (getLocalBounds());

        auto box = boxBounds();
        px::drawSteppedBox (g, box, px::kSurface, px::kYellow, px::kLightYel, 3);

        auto inner = box.reduced (14, 12);
        auto header = inner.removeFromTop (24);

        // Trái tim pixel + tiêu đề
        px::drawSprite (g, px::iconHeart(), header.getX() + 4, header.getY() + 3, 2);
        g.setFont (px::fontVi (22.0f));
        g.setColour (px::kYellow);
        g.drawText (U8 ("ỦNG HỘ ILLUKEY"), header.withTrimmedLeft (28),
                    juce::Justification::centredLeft, false);

        inner.removeFromTop (6);
        auto qrArea = inner.withTrimmedBottom (40);

        if (qrImage.isValid())
        {
            const int side = juce::jmin (qrArea.getWidth(), qrArea.getHeight()) - 8;
            auto dst = qrArea.withSizeKeepingCentre (side, side);
            g.setColour (px::kYellow);
            g.drawRect (dst.expanded (2), 2);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.drawImage (qrImage, dst.toFloat(), juce::RectanglePlacement::centred);
        }
        else
        {
            g.setFont (px::fontVi (18.0f));
            g.setColour (px::kRed);
            g.drawText (U8 ("Không tìm thấy ảnh donate_qr.png"), qrArea, juce::Justification::centred, true);
        }
    }

    void DonateOverlay::resized()
    {
        auto box = boxBounds().reduced (14, 12);
        closeBtn.setBounds (box.removeFromBottom (30).withSizeKeepingCentre (110, 30));
    }

    void DonateOverlay::mouseDown (const juce::MouseEvent& e)
    {
        if (! boxBounds().contains (e.getPosition()))
            dismiss();
    }

    // =========================================================================

    class FeedbackOverlay::SendThread final : public juce::Thread
    {
    public:
        SendThread (juce::Component::SafePointer<FeedbackOverlay> ownerIn,
                    juce::String categoryIn,
                    juce::String contactIn,
                    juce::String messageIn)
            : juce::Thread ("ILLUKEY-Feedback"),
              owner (ownerIn),
              category (std::move (categoryIn)),
              contact (std::move (contactIn)),
              message (std::move (messageIn))
        {
            startThread (juce::Thread::Priority::low);
        }

        ~SendThread() override
        {
            signalThreadShouldExit();
            stopThread (4000);
        }

    private:
        void run() override
        {
            juce::String platform =
               #if JUCE_MAC
                "macOS";
               #elif JUCE_WINDOWS
                "Windows";
               #else
                "Other";
               #endif

            auto url = juce::URL ("https://illutic.com/")
                           .withParameter ("form-name", "illukey-feedback")
                           .withParameter ("category", category)
                           .withParameter ("contact", contact)
                           .withParameter ("message", message)
                           .withParameter ("version", ILLUKEY_VERSION_STRING)
                           .withParameter ("platform", platform);

            int statusCode = 0;
            auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                            .withConnectionTimeoutMs (6000)
                            .withNumRedirectsToFollow (3)
                            .withStatusCode (&statusCode)
                            .withExtraHeaders ("Content-Type: application/x-www-form-urlencoded\r\n");

            bool ok = false;
            if (! threadShouldExit())
            {
                if (auto stream = url.createInputStream (opts))
                {
                    stream->readEntireStreamAsString();
                    ok = (statusCode >= 200 && statusCode < 400);
                }
            }

            if (threadShouldExit())
                return;

            auto safeOwner = owner;
            juce::MessageManager::callAsync ([safeOwner, ok]()
            {
                if (auto* self = safeOwner.getComponent())
                {
                    self->sending = false;
                    self->sendBtn.setEnabled (true);
                    if (ok)
                    {
                        self->statusError = false;
                        self->statusMsg = U8 ("Đã gửi thành công! Cảm ơn bạn đã góp ý cho ILLUKEY.");
                        self->messageInput.clear();
                    }
                    else
                    {
                        self->statusError = true;
                        self->statusMsg = U8 ("Không gửi được (mất mạng?). Bạn thử bấm 'NHẮN IG' nhé!");
                    }
                    self->repaint();
                }
            });
        }

        juce::Component::SafePointer<FeedbackOverlay> owner;
        juce::String category;
        juce::String contact;
        juce::String message;
    };

    FeedbackOverlay::FeedbackOverlay()
        : catBugBtn  (U8 ("BÁO LỖI"), true),
          catIdeaBtn (U8 ("GÓP Ý"), false),
          catHelpBtn (U8 ("HỖ TRỢ"), false),
          igBtn      (U8 ("NHẮN IG"), false),
          closeBtn   (U8 ("ĐÓNG"), false),
          sendBtn    (U8 ("GỬI NGAY"), true)
    {
        setVisible (false);

        auto styleBtn = [] (PixelButton& b, float sz) { b.setFontSize (sz); };
        styleBtn (catBugBtn,  16.0f);
        styleBtn (catIdeaBtn, 16.0f);
        styleBtn (catHelpBtn, 16.0f);
        styleBtn (igBtn,      16.0f);
        styleBtn (closeBtn,   16.0f);
        styleBtn (sendBtn,    17.0f);

        auto styleEditor = [] (juce::TextEditor& ed, const juce::String& placeholder, bool multi)
        {
            ed.setMultiLine (multi);
            ed.setReturnKeyStartsNewLine (multi);
            ed.setScrollbarsShown (multi);
            ed.setFont (px::fontVi (17.0f));
            ed.setColour (juce::TextEditor::backgroundColourId, px::kBg);
            ed.setColour (juce::TextEditor::outlineColourId,    px::kDarkYel);
            ed.setColour (juce::TextEditor::focusedOutlineColourId, px::kYellow);
            ed.setColour (juce::TextEditor::textColourId,       px::kLightYel);
            ed.setColour (juce::TextEditor::highlightColourId,  px::kDarkYel);
            ed.setColour (juce::TextEditor::highlightedTextColourId, px::kBg);
            ed.setColour (juce::CaretComponent::caretColourId,  px::kYellow);
            ed.setTextToShowWhenEmpty (placeholder, px::kDarkYel);
        };

        styleEditor (contactInput, U8 ("IG / Email để nhận phản hồi (không bắt buộc)..."), false);
        styleEditor (messageInput, U8 ("Nhập lỗi gặp phải, góp ý tính năng hoặc câu hỏi cần hỗ trợ..."), true);

        catBugBtn.onClick  = [this]() { if (onClickSound) onClickSound(); setCategory (0); };
        catIdeaBtn.onClick = [this]() { if (onClickSound) onClickSound(); setCategory (1); };
        catHelpBtn.onClick = [this]() { if (onClickSound) onClickSound(); setCategory (2); };
        igBtn.onClick = [this]()
        {
            if (onClickSound) onClickSound();
            juce::URL (kInstagramUrl).launchInDefaultBrowser();
        };
        closeBtn.onClick = [this]() { if (onClickSound) onClickSound(); dismiss(); };
        sendBtn.onClick  = [this]() { if (onClickSound) onClickSound(); submitFeedback(); };

        addAndMakeVisible (catBugBtn);
        addAndMakeVisible (catIdeaBtn);
        addAndMakeVisible (catHelpBtn);
        addAndMakeVisible (contactInput);
        addAndMakeVisible (messageInput);
        addAndMakeVisible (igBtn);
        addAndMakeVisible (closeBtn);
        addAndMakeVisible (sendBtn);
    }

    FeedbackOverlay::~FeedbackOverlay()
    {
        sendThread.reset();
    }

    void FeedbackOverlay::show()
    {
        statusMsg.clear();
        statusError = false;
        setVisible (true);
        toFront (true);
        resized();
        repaint();
    }

    void FeedbackOverlay::dismiss()
    {
        setVisible (false);
    }

    void FeedbackOverlay::setCategory (int idx)
    {
        categoryIdx = idx;
        catBugBtn.setPrimary  (idx == 0);
        catIdeaBtn.setPrimary (idx == 1);
        catHelpBtn.setPrimary (idx == 2);
        repaint();
    }

    void FeedbackOverlay::submitFeedback()
    {
        if (sending)
            return;
        auto msg = messageInput.getText().trim();
        if (msg.isEmpty())
        {
            statusError = true;
            statusMsg = U8 ("Bạn hãy nhập nội dung trước khi gửi nhé!");
            repaint();
            return;
        }

        const char* cats[3] = { "Báo lỗi", "Góp ý", "Hỗ trợ" };
        sending = true;
        statusError = false;
        statusMsg = U8 ("Đang gửi về ILLUTIC...");
        sendBtn.setEnabled (false);
        repaint();

        sendThread = std::make_unique<SendThread> (
            juce::Component::SafePointer<FeedbackOverlay> (this),
            U8 (cats[juce::jlimit (0, 2, categoryIdx)]),
            contactInput.getText().trim(),
            msg);
    }

    juce::Rectangle<int> FeedbackOverlay::boxBounds() const
    {
        return getLocalBounds().withSizeKeepingCentre (472, 336);
    }

    void FeedbackOverlay::paint (juce::Graphics& g)
    {
        g.setColour (px::kBg.withAlpha (0.86f));
        g.fillRect (getLocalBounds());

        auto box = boxBounds();
        px::drawSteppedBox (g, box, px::kSurface, px::kYellow, px::kLightYel, 3);

        auto inner = box.reduced (16, 12);
        auto titleArea = inner.removeFromTop (24);
        g.setFont (px::fontVi (22.0f));
        g.setColour (px::kYellow);
        g.drawText (U8 ("GÓP Ý & HỖ TRỢ KHÁCH HÀNG"), titleArea, juce::Justification::centredLeft, false);

        g.setFont (px::fontLogo (7.0f));
        g.setColour (px::kDarkYel);
        g.drawText ("v" ILLUKEY_VERSION_STRING, titleArea, juce::Justification::centredRight, false);

        g.setColour (px::kDarkYel);
        g.fillRect (inner.getX(), titleArea.getBottom() + 2, inner.getWidth(), 2);

        if (statusMsg.isNotEmpty())
        {
            auto stArea = box.reduced (16, 12).withTrimmedBottom (38).removeFromBottom (22);
            g.setFont (px::fontVi (16.0f));
            g.setColour (statusError ? px::kRed : px::kLightYel);
            g.drawText (statusMsg, stArea, juce::Justification::centredLeft, true);
        }
    }

    void FeedbackOverlay::resized()
    {
        auto inner = boxBounds().reduced (16, 12);
        inner.removeFromTop (34); // title + divider

        // 3 nút chọn loại
        auto catRow = inner.removeFromTop (28);
        const int cw = (catRow.getWidth() - 16) / 3;
        catBugBtn.setBounds  (catRow.removeFromLeft (cw));
        catRow.removeFromLeft (8);
        catIdeaBtn.setBounds (catRow.removeFromLeft (cw));
        catRow.removeFromLeft (8);
        catHelpBtn.setBounds (catRow);

        inner.removeFromTop (10);
        contactInput.setBounds (inner.removeFromTop (28));

        inner.removeFromTop (8);
        auto btnRow = inner.removeFromBottom (32);
        inner.removeFromBottom (26); // chừa chỗ cho dòng trạng thái
        messageInput.setBounds (inner);

        igBtn.setBounds (btnRow.removeFromLeft (100));
        sendBtn.setBounds (btnRow.removeFromRight (114));
        btnRow.removeFromRight (8);
        closeBtn.setBounds (btnRow.removeFromRight (82));
    }

    void FeedbackOverlay::mouseDown (const juce::MouseEvent& e)
    {
        if (! boxBounds().contains (e.getPosition()))
            dismiss();
    }
}
