#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include "FileTags.h"

namespace illukey
{
    enum class Activity { idle, copying, downloading, analyzing };
    enum class StatusKind { info, busy, success, error };
    enum class ModelEvent { analyzedOne, downloadDone, failed, filesChanged };

    /** Trạng thái của plugin + hàng đợi việc nặng.
        - Mọi hàm public (trừ getState/setState) chỉ gọi trên message thread.
        - Việc nặng (chép file, gọi engine dò/tải) chạy trên 1 thread riêng (Worker),
          kết quả báo về bằng MessageManager::callAsync. */
    class AppModel
    {
    public:
        struct Listener
        {
            virtual ~Listener() = default;
            virtual void modelChanged() = 0;
            virtual void modelEvent (ModelEvent) {}
        };

        AppModel();
        ~AppModel();

        void addListener (Listener* l)    { listeners.add (l); }
        void removeListener (Listener* l) { listeners.remove (l); }

        // ---- đọc trạng thái ----
        const juce::Array<juce::File>& getFiles() const { return files; }
        const juce::String& getStatus() const           { return status; }
        StatusKind getStatusKind() const                { return statusKind; }
        int getStatusSerial() const                     { return statusSerial; }
        float getProgress() const                       { return progress; }   // <0: không xác định
        Activity getActivity() const                    { return activity; }
        bool isBusy() const                             { return activity != Activity::idle || pendingJobs > 0; }
        bool isDownloading() const                      { return downloadQueued; }
        int getPendingJobs() const                      { return pendingJobs; }

        // ---- lựa chọn trong "túi đồ" ----
        juce::Array<juce::File> selection;
        juce::File current;
        void setSelection (const juce::Array<juce::File>& sel, const juce::File& cur);

        // ---- tuỳ chọn người dùng (lưu vào project) ----
        juce::String format { "mp3" };
        bool soundOn = false;
        juce::String urlDraft;
        void setFormat (const juce::String& f);
        void setSoundOn (bool b);

        // ---- hành động ----
        void addDropped (const juce::Array<juce::File>& paths);   // chép vào YT2FL rồi dò bản sao
        juce::String checkScanSelected() const;                   // rỗng = OK, cần hỏi xác nhận
        void analyzePaths (const juce::StringArray& paths);
        juce::String checkScale() const;                          // rỗng = OK, cần hỏi xác nhận
        void scaleBpm (double factor);
        void startDownload (const juce::String& url);
        void showTag (const juce::File& f);
        void setStatus (const juce::String& s, StatusKind k);
        void refreshFromDisk();
        void checkEngine();

        // ---- lưu trạng thái (gọi được từ mọi thread) ----
        void getState (juce::MemoryBlock& dest);
        void setState (const void* data, int size);

    private:
        class Worker;
        friend class Worker;

        void post (std::function<void (AppModel&)> fn);
        void notify();
        void emit (ModelEvent e);
        void stateDirty();
        void applyState (const juce::ValueTree& tree);

        void addFile (const juce::File& f);
        void replacePath (const juce::File& oldF, const juce::File& newF);
        void jobFinished (bool wasDownload);

        juce::Array<juce::File> files;
        juce::String status;
        StatusKind statusKind = StatusKind::info;
        int statusSerial = 0;
        float progress = 0.0f;
        Activity activity = Activity::idle;
        int pendingJobs = 0;
        bool downloadQueued = false;

        juce::ListenerList<Listener> listeners;
        juce::CriticalSection stateLock;
        juce::MemoryBlock cachedState;

        std::unique_ptr<Worker> worker;

        JUCE_DECLARE_WEAK_REFERENCEABLE (AppModel)
        JUCE_DECLARE_NON_COPYABLE (AppModel)
    };
}
