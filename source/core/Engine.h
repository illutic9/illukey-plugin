#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>

namespace illukey
{
    /** Gọi illukey-engine (PyInstaller) bằng juce::ChildProcess.
        Mọi hàm run() đều BLOCKING — chỉ gọi từ thread làm việc, không bao giờ
        từ audio thread hay message thread. */
    class EngineRunner
    {
    public:
        struct Location
        {
            juce::File exe;
            juce::String problem; // rỗng nếu dùng được
            bool ok() const { return problem.isEmpty(); }
        };

        /** Thứ tự tìm: biến môi trường ILLUKEY_ENGINE, rồi <dataDir>/engine/illukey-engine[.exe],
            <dataDir>/illukey-engine/illukey-engine[.exe], <dataDir>/illukey-engine[.exe]. */
        static Location locate();
        static juce::String exeName();
        static juce::File expectedDir();

        using EventFn = std::function<void (const juce::var&)>;

        /** Chạy engine với args, gọi onEvent cho mỗi dòng JSON. Trả về true nếu tiến trình
            kết thúc bình thường (exit code 0). error chứa mô tả nếu không chạy được. */
        bool run (const juce::StringArray& args, const EventFn& onEvent, juce::String& error);

        /** Huỷ (thread-safe): kill tiến trình con đang chạy. */
        void cancel();

    private:
        juce::CriticalSection lock;
        juce::ChildProcess* current = nullptr;
        std::atomic<bool> cancelled { false };
    };
}
