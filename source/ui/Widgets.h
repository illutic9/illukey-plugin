#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PixelGfx.h"

namespace illukey
{
    /** Nút pixel 3D: có bóng dưới và lún xuống 2px khi bấm. */
    class PixelButton : public juce::Button
    {
    public:
        explicit PixelButton (const juce::String& label, bool primaryStyle = false);

        void setIcon (const juce::Image* img, int scale = 2);
        void setPrimary (bool p)      { primary = p; repaint(); }
        void setDanger (bool d)       { danger = d; repaint(); }
        void setUseLogoFont (bool b)  { useLogoFont = b; repaint(); }
        void setFontSize (float sz)   { fontSize = sz; repaint(); }

        void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    private:
        bool primary = false;
        bool danger = false;
        bool useLogoFont = false;
        float fontSize = 18.0f;
        const juce::Image* icon = nullptr;
        int iconScale = 2;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PixelButton)
    };

    /** Hộp nhập link YouTube phong cách hộp thoại RPG. */
    class PixelUrlInput : public juce::Component
    {
    public:
        PixelUrlInput();

        juce::String getText() const { return editor.getText(); }
        void setText (const juce::String& s);
        void clear() { editor.clear(); }

        std::function<void()> onReturn;

        void paint (juce::Graphics& g) override;
        void resized() override;

    private:
        juce::TextEditor editor;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PixelUrlInput)
    };

    /** Nút chọn định dạng MP3 / WAV kiểu 8-bit. */
    class PixelFormatToggle : public juce::Component
    {
    public:
        PixelFormatToggle();

        void setFormat (const juce::String& fmt);
        juce::String getFormat() const { return format; }

        std::function<void (const juce::String&)> onChange;

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        juce::String format { "mp3" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PixelFormatToggle)
    };

    /** Thanh tiến trình dạng thanh máu (HP bar) đổi ô theo %. */
    class HpProgressBar : public juce::Component
    {
    public:
        HpProgressBar();

        void setProgress (float p, bool busy, bool error); // p < 0: marquee
        void tick();

        void paint (juce::Graphics& g) override;

    private:
        float progress = 0.0f;
        bool isBusy = false;
        bool isError = false;
        int marquee = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HpProgressBar)
    };
}
