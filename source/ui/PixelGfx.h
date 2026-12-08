#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>

namespace illukey::px
{
    // Bảng màu NGHIÊM NGẶT (chỉ đúng 7 màu theo đặc tả)
    inline const juce::Colour kBg       { 0xFF0B0B0B }; // nền đen
    inline const juce::Colour kSurface  { 0xFF1A1A1A }; // đen sáng cho ô & khung
    inline const juce::Colour kYellow   { 0xFFFFD21F }; // vàng chính
    inline const juce::Colour kDarkYel  { 0xFFB38F00 }; // vàng đậm (bóng, viền dưới)
    inline const juce::Colour kLightYel { 0xFFFFF1A8 }; // vàng nhạt (highlight)
    inline const juce::Colour kWhite    { 0xFFFFFFFF }; // trắng (rất ít: đốm sáng/chữ nổi)
    inline const juce::Colour kRed      { 0xFFE63946 }; // đỏ (CHỈ cho trạng thái lỗi)

    // Kích thước cửa sổ logic cố định
    inline constexpr int kWinW = 640;
    inline constexpr int kWinH = 480;

    // Font pixel nhúng từ BinaryData
    juce::Font fontLogo (float size);       // Press Start 2P (logo, badge, số, ASCII)
    juce::Font fontVi (float size);         // VT323 (tiếng Việt đầy đủ dấu, pixel)

    /** Vẽ khung hộp cắt góc kiểu bậc thang (2px step, viền 2px logic, không bo tròn mượt). */
    void drawSteppedBox (juce::Graphics& g,
                         juce::Rectangle<int> r,
                         juce::Colour fill,
                         juce::Colour border,
                         juce::Colour innerHighlight = juce::Colours::transparentBlack,
                         int borderPx = 2);

    /** Vẽ nút pixel 3D: có bóng dưới và lún xuống 2px khi bấm. */
    void drawPixelButton (juce::Graphics& g,
                          juce::Rectangle<int> r,
                          bool isDown,
                          bool isHover,
                          bool isEnabled,
                          bool primary = false,
                          bool danger  = false);

    /** Vẽ viền đứt nét pixel (cho vùng thả file). */
    void drawDashedPixelBox (juce::Graphics& g,
                             juce::Rectangle<int> r,
                             juce::Colour colour,
                             int dashLen = 6,
                             int gapLen = 4,
                             int thick = 2,
                             int phase = 0);

    /** Vẽ sprite pixel với nearest-neighbor theo hệ số nguyên. */
    void drawSprite (juce::Graphics& g, const juce::Image& sprite, int x, int y, int scale);

    /** Tạo juce::Image từ lưới ASCII (mỗi ký tự ánh xạ sang 1 màu trong bảng màu). */
    juce::Image makeSprite (int w, int h, const char* const* rows);

    // Các icon pixel tự thiết kế (100% original)
    const juce::Image& iconHeart();
    const juce::Image& iconInstagram();
    const juce::Image& iconCoin (int frame);      // 4 frame xoay đồng xu
    const juce::Image& iconSpeaker (bool on);
    const juce::Image& iconFolder();
}
