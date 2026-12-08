#include "Engine.h"
#include "FileTags.h"
#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

namespace illukey
{
    juce::String EngineRunner::exeName()
    {
       #if JUCE_WINDOWS
        return "illukey-engine.exe";
       #else
        return "illukey-engine";
       #endif
    }

    juce::File EngineRunner::expectedDir()
    {
        return dataDir().getChildFile ("engine");
    }

    EngineRunner::Location EngineRunner::locate()
    {
        Location loc;
        juce::Array<juce::File> candidates;

        auto env = juce::SystemStats::getEnvironmentVariable ("ILLUKEY_ENGINE", {});
        if (env.isNotEmpty())
            candidates.add (juce::File (env));

        auto d = dataDir();
        candidates.add (d.getChildFile ("engine").getChildFile (exeName()));
        candidates.add (d.getChildFile ("illukey-engine").getChildFile (exeName()));
        candidates.add (d.getChildFile (exeName()));

        // Đường dẫn cài đặt toàn hệ thống (dùng bởi bộ cài .pkg trên macOS và .exe trên Windows)
       #if JUCE_MAC
        auto sysDir = juce::File ("/Library/Application Support/ILLUKEY");
       #else
        auto sysDir = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)
                          .getChildFile ("ILLUKEY");
       #endif
        candidates.add (sysDir.getChildFile ("engine").getChildFile (exeName()));
        candidates.add (sysDir.getChildFile (exeName()));

        for (auto& c : candidates)
        {
            if (c.existsAsFile())
            {
                loc.exe = c;
               #if ! JUCE_WINDOWS
                if (::access (c.getFullPathName().toRawUTF8(), X_OK) != 0)
                {
                    loc.problem = U8 ("Engine không có quyền chạy. Mở Terminal: chmod +x \"")
                                  + c.getFullPathName() + "\" && xattr -cr \""
                                  + c.getParentDirectory().getFullPathName() + "\"";
                    return loc;
                }
               #endif
                return loc;
            }
        }

        loc.problem = U8 ("Thiếu engine! Chép thư mục engine vào: ") + expectedDir().getFullPathName()
                      + " (xem README)";
        return loc;
    }

    bool EngineRunner::run (const juce::StringArray& args, const EventFn& onEvent, juce::String& error)
    {
        auto loc = locate();
        if (! loc.ok())
        {
            error = loc.problem;
            return false;
        }

        juce::StringArray cmd;
        cmd.add (loc.exe.getFullPathName());
        cmd.addArray (args);

        juce::ChildProcess proc;
        cancelled = false;

        if (! proc.start (cmd, juce::ChildProcess::wantStdOut))
        {
           #if JUCE_MAC
            error = U8 ("Không chạy được engine (macOS chặn?). Thử: xattr -cr \"")
                    + loc.exe.getParentDirectory().getFullPathName() + "\"";
           #else
            error = U8 ("Không chạy được engine: ") + loc.exe.getFullPathName()
                    + U8 (" (antivirus chặn?)");
           #endif
            return false;
        }

        {
            const juce::ScopedLock sl (lock);
            current = &proc;
        }

        juce::MemoryBlock pending;
        // ChildProcess::readProcessOutput chờ đến khi đủ số byte yêu cầu (cả POSIX lẫn Windows),
        // nên đọc từng byte để nhận tiến độ ngay khi engine in ra (lượng dữ liệu rất nhỏ).
        char buffer[1];
        bool sawAnyJson = false;

        auto flushLines = [&] (bool final)
        {
            auto* data = static_cast<const char*> (pending.getData());
            auto size = pending.getSize();
            size_t start = 0;
            for (size_t i = 0; i < size; ++i)
            {
                if (data[i] == '\n' || (final && i == size - 1))
                {
                    auto end = (data[i] == '\n') ? i : i + 1;
                    auto line = juce::String::fromUTF8 (data + start, (int) (end - start)).trim();
                    start = i + 1;
                    if (line.startsWithChar ('{'))
                    {
                        auto v = juce::JSON::parse (line);
                        if (v.isObject())
                        {
                            sawAnyJson = true;
                            if (onEvent)
                                onEvent (v);
                        }
                    }
                }
            }
            if (start > 0)
            {
                juce::MemoryBlock rest (data + start, size - start);
                pending.swapWith (rest);
            }
        };

        for (;;)
        {
            if (cancelled)
                break;
            auto n = proc.readProcessOutput (buffer, (int) sizeof (buffer));
            if (n <= 0)
            {
                if (! proc.isRunning())
                    break;
                juce::Thread::sleep (20);
                continue;
            }
            pending.append (buffer, (size_t) n);
            if (buffer[0] == '\n')
                flushLines (false);
        }
        if (pending.getSize() > 0)
            flushLines (true);

        {
            const juce::ScopedLock sl (lock);
            current = nullptr;
        }

        if (cancelled)
        {
            proc.kill();
            error = U8 ("Đã huỷ");
            return false;
        }

        proc.waitForProcessToFinish (5000);
        auto code = proc.getExitCode();

        if (! sawAnyJson)
        {
            error = U8 ("Engine không trả kết quả (exit ") + juce::String ((int) code) + "). Xem "
                    + dataDir().getChildFile ("engine.log").getFullPathName();
            return false;
        }
        return code == 0;
    }

    void EngineRunner::cancel()
    {
        cancelled = true;
        const juce::ScopedLock sl (lock);
        if (current != nullptr)
            current->kill();
    }
}
