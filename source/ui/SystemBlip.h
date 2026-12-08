#pragma once

namespace illukey
{
    enum class BlipKind { click, success, error };

    /** Âm thanh blip 8-bit TÙY CHỌN (mặc định TẮT).
        Phát qua âm thanh hệ thống (KHÔNG động vào audio thread của DAW). */
    void playSystemBlip (BlipKind kind, bool enabled);
}
