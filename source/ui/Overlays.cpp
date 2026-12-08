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
}
