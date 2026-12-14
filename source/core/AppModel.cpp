#include "AppModel.h"
#include "Engine.h"
#include <deque>
#include <cmath>

namespace illukey
{
    namespace
    {
        struct Job
        {
            enum class Kind { copyAndAnalyze, analyze, download };
            Kind kind = Kind::analyze;
            juce::Array<juce::File> files;
            juce::String url;
            juce::String format;
        };

        const juce::Identifier kStateRoot  { "ILLUKEYState" };
        const juce::Identifier kFilesNode  { "Files" };
        const juce::Identifier kFileNode   { "File" };
        const juce::Identifier kPathProp   { "path" };
        const juce::Identifier kFormatProp { "format" };
        const juce::Identifier kSoundProp  { "soundOn" };
        const juce::Identifier kUrlProp    { "urlDraft" };
    }

    class AppModel::Worker : public juce::Thread
    {
    public:
        explicit Worker (AppModel& ownerIn)
            : juce::Thread ("ILLUKEY-Worker"), owner (ownerIn)
        {
            startThread (juce::Thread::Priority::normal);
        }

        ~Worker() override
        {
            stop();
        }

        void stop()
        {
            signalThreadShouldExit();
            engine.cancel();
            wake.signal();
            stopThread (5000);
        }

        void enqueue (Job j)
        {
            {
                const juce::ScopedLock sl (queueLock);
                queue.push_back (std::move (j));
            }
            wake.signal();
        }

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                Job job;
                bool hasJob = false;
                {
                    const juce::ScopedLock sl (queueLock);
                    if (! queue.empty())
                    {
                        job = std::move (queue.front());
                        queue.pop_front();
                        hasJob = true;
                    }
                }
                if (! hasJob)
                {
                    wake.wait (250);
                    continue;
                }

                switch (job.kind)
                {
                    case Job::Kind::copyAndAnalyze: runCopyAndAnalyze (job.files); break;
                    case Job::Kind::analyze:        runAnalyze (job.files);        break;
                    case Job::Kind::download:       runDownload (job.url, job.format); break;
                }
            }
        }

        void runCopyAndAnalyze (const juce::Array<juce::File>& sources)
        {
            auto outDir = outputDir();
            auto res = outDir.createDirectory();
            if (res.failed())
            {
                auto msg = U8 ("Không tạo được thư mục ") + outDir.getFullPathName();
                owner.post ([msg] (AppModel& m) {
                    m.setStatus (msg, StatusKind::error);
                    m.emit (ModelEvent::failed);
                    m.jobFinished (false);
                });
                return;
            }

            juce::Array<juce::File> toAnalyze;
            int total = sources.size();
            int copiedCount = 0;

            for (int i = 0; i < total && ! threadShouldExit(); ++i)
            {
                const auto& src = sources[i];
                auto dest = outDir.getChildFile (src.getFileName());
                float pct = total > 0 ? float (i) / float (total) : 0.0f;

                owner.post ([name = src.getFileName(), pct] (AppModel& m) {
                    m.activity = Activity::copying;
                    m.progress = pct;
                    m.setStatus (U8 ("Đang chép: ") + name, StatusKind::busy);
                });

                if (! dest.existsAsFile())
                {
                    if (! src.copyFileTo (dest))
                    {
                        auto err = U8 ("Lỗi chép ") + src.getFileName();
                        owner.post ([err] (AppModel& m) {
                            m.setStatus (err, StatusKind::error);
                            m.emit (ModelEvent::failed);
                        });
                        continue;
                    }
                }

                ++copiedCount;
                bool needsTag = ! readTag (dest).has_value();
                if (needsTag)
                    toAnalyze.add (dest);

                owner.post ([dest] (AppModel& m) {
                    m.addFile (dest);
                });
            }

            if (threadShouldExit())
                return;

            if (! toAnalyze.isEmpty())
            {
                runAnalyze (toAnalyze);
                return;
            }

            owner.post ([copiedCount] (AppModel& m) {
                if (copiedCount > 0)
                    m.setStatus (U8 ("File đã có sẵn BPM/key trong tên"), StatusKind::info);
                m.jobFinished (false);
            });
        }

        void runAnalyze (const juce::Array<juce::File>& targets)
        {
            if (targets.isEmpty())
            {
                owner.post ([] (AppModel& m) { m.jobFinished (false); });
                return;
            }

            juce::StringArray args;
            args.add ("analyze");
            for (const auto& f : targets)
                args.add (f.getFullPathName());

            int total = targets.size();
            int doneCount = 0;
            int okCount = 0;
            juce::String lastError;

            owner.post ([first = targets[0].getFileName()] (AppModel& m) {
                m.activity = Activity::analyzing;
                m.progress = -1.0f;
                m.setStatus (U8 ("Đang dò BPM & Key: ") + first, StatusKind::busy);
            });

            juce::String runError;
            engine.run (args, [&] (const juce::var& ev)
            {
                auto type = ev.getProperty ("event", "").toString();
                if (type == "start")
                {
                    auto filePath = ev.getProperty ("file", "").toString();
                    int idx = (int) ev.getProperty ("index", 0);
                    float pct = total > 1 ? float (idx) / float (total) : -1.0f;
                    auto name = juce::File (filePath).getFileName();
                    owner.post ([name, pct] (AppModel& m) {
                        m.activity = Activity::analyzing;
                        m.progress = pct;
                        m.setStatus (U8 ("Đang dò BPM & Key: ") + name, StatusKind::busy);
                    });
                }
                else if (type == "result")
                {
                    ++doneCount;
                    bool ok = (bool) ev.getProperty ("ok", false);
                    juce::File oldFile (ev.getProperty ("file", "").toString());
                    float pct = total > 0 ? float (doneCount) / float (total) : 1.0f;

                    if (ok)
                    {
                        double bpm = (double) ev.getProperty ("bpm", 0.0);
                        auto key = ev.getProperty ("key", "").toString();
                        juce::File renamed;
                        auto r = tagFile (oldFile, bpm, key, renamed);
                        if (r.wasOk())
                        {
                            ++okCount;
                            auto desc = describe (bpm, key);
                            owner.post ([oldFile, renamed, desc, pct] (AppModel& m) {
                                m.replacePath (oldFile, renamed);
                                m.progress = pct;
                                m.setStatus (U8 ("Xong! ") + desc, StatusKind::success);
                                m.emit (ModelEvent::analyzedOne);
                            });
                        }
                        else
                        {
                            lastError = r.getErrorMessage();
                            owner.post ([err = lastError] (AppModel& m) {
                                m.setStatus (U8 ("Lỗi đổi tên: ") + err, StatusKind::error);
                                m.emit (ModelEvent::failed);
                            });
                        }
                    }
                    else
                    {
                        lastError = oldFile.getFileName() + ": " + ev.getProperty ("error", "").toString();
                        owner.post ([err = lastError] (AppModel& m) {
                            m.setStatus (U8 ("Lỗi: ") + err, StatusKind::error);
                            m.emit (ModelEvent::failed);
                        });
                    }
                }
            }, runError);

            owner.post ([runError, okCount, lastError] (AppModel& m) {
                if (runError.isNotEmpty())
                {
                    m.setStatus (runError, StatusKind::error);
                    m.emit (ModelEvent::failed);
                }
                else if (okCount == 0 && lastError.isNotEmpty())
                {
                    m.setStatus (U8 ("Lỗi: ") + lastError, StatusKind::error);
                    m.emit (ModelEvent::failed);
                }
                m.jobFinished (false);
            });
        }

        void runDownload (const juce::String& url, const juce::String& fmt)
        {
            owner.post ([] (AppModel& m) {
                m.activity = Activity::downloading;
                m.progress = 0.0f;
                m.setStatus (U8 ("Đang lấy thông tin YouTube..."), StatusKind::busy);
            });

            juce::StringArray args { "download", url, fmt };
            juce::File downloadedFile;
            bool taggedOk = false;
            juce::String taggedDesc;
            juce::String errMsg;

            juce::String runError;
            engine.run (args, [&] (const juce::var& ev)
            {
                auto type = ev.getProperty ("event", "").toString();
                if (type == "progress")
                {
                    auto pctVar = ev.getProperty ("percent", juce::var());
                    float pct = pctVar.isVoid() ? -1.0f : juce::jlimit (0.0f, 1.0f, float (double (pctVar) / 100.0));
                    auto text = ev.getProperty ("text", U8 ("Đang tải...")).toString();
                    owner.post ([text, pct] (AppModel& m) {
                        m.activity = Activity::downloading;
                        m.progress = pct;
                        m.setStatus (text, StatusKind::busy);
                    });
                }
                else if (type == "status")
                {
                    auto stage = ev.getProperty ("stage", "").toString();
                    auto text  = ev.getProperty ("text", "").toString();
                    Activity act = (stage == "analyze") ? Activity::analyzing : Activity::downloading;
                    owner.post ([text, act] (AppModel& m) {
                        m.activity = act;
                        m.progress = -1.0f;
                        m.setStatus (text, StatusKind::busy);
                    });
                }
                else if (type == "downloaded")
                {
                    downloadedFile = juce::File (ev.getProperty ("path", "").toString());
                    if (downloadedFile.existsAsFile())
                    {
                        owner.post ([f = downloadedFile] (AppModel& m) {
                            m.addFile (f);
                        });
                    }
                }
                else if (type == "result")
                {
                    bool ok = (bool) ev.getProperty ("ok", false);
                    juce::File oldFile (ev.getProperty ("file", "").toString());
                    if (ok)
                    {
                        double bpm = (double) ev.getProperty ("bpm", 0.0);
                        auto key = ev.getProperty ("key", "").toString();
                        juce::File renamed;
                        if (tagFile (oldFile, bpm, key, renamed).wasOk())
                        {
                            downloadedFile = renamed;
                            taggedOk = true;
                            taggedDesc = describe (bpm, key);
                            owner.post ([oldFile, renamed] (AppModel& m) {
                                m.replacePath (oldFile, renamed);
                            });
                        }
                    }
                    else
                    {
                        errMsg = ev.getProperty ("error", "").toString();
                    }
                }
                else if (type == "error")
                {
                    errMsg = ev.getProperty ("error", "").toString();
                }
            }, runError);

            owner.post ([runError, errMsg, downloadedFile, taggedOk, taggedDesc] (AppModel& m) {
                if (runError.isNotEmpty())
                {
                    m.setStatus (runError, StatusKind::error);
                    m.emit (ModelEvent::failed);
                }
                else if (downloadedFile.existsAsFile())
                {
                    m.addFile (downloadedFile);
                    m.urlDraft.clear();
                    m.progress = 1.0f;
                    if (taggedOk)
                    {
                        m.setStatus (U8 ("Xong! ") + taggedDesc, StatusKind::success);
                        m.emit (ModelEvent::downloadDone);
                    }
                    else
                    {
                        m.setStatus (U8 ("Đã tải, nhưng không dò được BPM/key"), StatusKind::info);
                        m.emit (ModelEvent::downloadDone);
                    }
                }
                else
                {
                    m.setStatus (U8 ("Lỗi: ") + (errMsg.isNotEmpty() ? errMsg : U8 ("Không tải được")), StatusKind::error);
                    m.emit (ModelEvent::failed);
                }
                m.jobFinished (true);
            });
        }

        AppModel& owner;
        EngineRunner engine;
        juce::CriticalSection queueLock;
        std::deque<Job> queue;
        juce::WaitableEvent wake;
    };

    // =========================================================================

    AppModel::AppModel()
    {
        status = U8 ("Sẵn sàng! Thả file nhạc hoặc dán link YouTube.");
        outputDir().createDirectory();
        refreshFromDisk();
        checkEngine();
        stateDirty();
        worker = std::make_unique<Worker> (*this);
    }

    AppModel::~AppModel()
    {
        if (worker != nullptr)
            worker->stop();
        worker.reset();
    }

    void AppModel::post (std::function<void (AppModel&)> fn)
    {
        juce::WeakReference<AppModel> weak (this);
        juce::MessageManager::callAsync ([weak, callback = std::move (fn)]()
        {
            if (auto* self = weak.get())
                callback (*self);
        });
    }

    void AppModel::notify()
    {
        listeners.call ([&] (Listener& l) { l.modelChanged(); });
    }

    void AppModel::emit (ModelEvent e)
    {
        listeners.call ([&] (Listener& l) { l.modelEvent (e); });
    }

    void AppModel::setStatus (const juce::String& s, StatusKind k)
    {
        status = s;
        statusKind = k;
        ++statusSerial;
        notify();
    }

    void AppModel::setSelection (const juce::Array<juce::File>& sel, const juce::File& cur)
    {
        selection = sel;
        current = cur;
        notify();
    }

    void AppModel::setFormat (const juce::String& f)
    {
        if (f == "mp3" || f == "wav")
        {
            format = f;
            stateDirty();
            notify();
        }
    }

    void AppModel::setSoundOn (bool b)
    {
        soundOn = b;
        stateDirty();
        notify();
    }

    void AppModel::addFile (const juce::File& f)
    {
        for (int i = 0; i < files.size(); ++i)
        {
            if (files[i] == f)
            {
                files.remove (i);
                break;
            }
        }
        files.insert (0, f);
        stateDirty();
        emit (ModelEvent::filesChanged);
        notify();
    }

    void AppModel::replacePath (const juce::File& oldF, const juce::File& newF)
    {
        bool found = false;
        for (int i = 0; i < files.size(); ++i)
        {
            if (files[i] == oldF)
            {
                files.set (i, newF);
                found = true;
                break;
            }
        }
        if (! found)
            addFile (newF);

        for (int i = 0; i < selection.size(); ++i)
            if (selection[i] == oldF)
                selection.set (i, newF);
        if (current == oldF)
            current = newF;

        stateDirty();
        emit (ModelEvent::filesChanged);
        notify();
    }

    void AppModel::refreshFromDisk()
    {
        auto disk = scanOutputDir();
        for (int i = disk.size() - 1; i >= 0; --i)
        {
            if (! files.contains (disk[i]))
                files.insert (0, disk[i]);
        }
        for (int i = files.size() - 1; i >= 0; --i)
        {
            if (! files[i].existsAsFile())
                files.remove (i);
        }
        stateDirty();
        emit (ModelEvent::filesChanged);
        notify();
    }

    void AppModel::checkEngine()
    {
        auto loc = EngineRunner::locate();
        if (! loc.ok())
            setStatus (loc.problem, StatusKind::error);
    }

    void AppModel::addDropped (const juce::Array<juce::File>& paths)
    {
        if (paths.isEmpty())
        {
            setStatus (U8 ("Không thấy file nhạc (mp3, wav, flac, m4a, ogg, aiff)"), StatusKind::error);
            emit (ModelEvent::failed);
            return;
        }
        ++pendingJobs;
        Job j;
        j.kind = Job::Kind::copyAndAnalyze;
        j.files = paths;
        worker->enqueue (std::move (j));
        notify();
    }

    juce::String AppModel::checkScanSelected() const
    {
        if (isBusy() || selection.isEmpty())
            return U8 ("Chọn file trước, hoặc đợi tác vụ đang chạy");
        return {};
    }

    void AppModel::analyzePaths (const juce::StringArray& paths)
    {
        juce::Array<juce::File> arr;
        for (const auto& p : paths)
        {
            juce::File f (p);
            if (f.existsAsFile())
                arr.add (f);
        }
        if (arr.isEmpty())
            return;
        ++pendingJobs;
        Job j;
        j.kind = Job::Kind::analyze;
        j.files = arr;
        worker->enqueue (std::move (j));
        notify();
    }

    juce::String AppModel::checkScale() const
    {
        if (isBusy())
            return U8 ("Đợi tác vụ đang chạy xong đã nhé");
        if (! current.existsAsFile())
            return U8 ("Chọn một file có BPM trước");
        if (! readTag (current).has_value())
            return U8 ("File chưa có BPM/Key trong tên");
        return {};
    }

    void AppModel::scaleBpm (double factor)
    {
        auto err = checkScale();
        if (err.isNotEmpty())
        {
            setStatus (err, StatusKind::info);
            return;
        }
        auto tag = readTag (current);
        if (! tag.has_value())
            return;
        double newBpm = std::max (1.0, std::round (tag->bpm * factor * 2.0) / 2.0);
        juce::File oldFile = current;
        juce::File renamed;
        auto r = tagFile (oldFile, newBpm, tag->key, renamed);
        if (r.failed())
        {
            setStatus (U8 ("Lỗi: ") + r.getErrorMessage(), StatusKind::error);
            emit (ModelEvent::failed);
            return;
        }
        replacePath (oldFile, renamed);
        setStatus (describe (newBpm, tag->key), StatusKind::success);
        emit (ModelEvent::analyzedOne);
    }

    void AppModel::startDownload (const juce::String& url)
    {
        auto trimmed = url.trim();
        urlDraft = trimmed;
        if (isBusy())
            return;
        if (! isYouTubeUrl (trimmed))
        {
            setStatus (U8 ("Link không phải YouTube!"), StatusKind::error);
            emit (ModelEvent::failed);
            return;
        }
        auto loc = EngineRunner::locate();
        if (! loc.ok())
        {
            setStatus (loc.problem, StatusKind::error);
            emit (ModelEvent::failed);
            return;
        }
        downloadQueued = true;
        ++pendingJobs;
        Job j;
        j.kind = Job::Kind::download;
        j.url = trimmed;
        j.format = format;
        worker->enqueue (std::move (j));
        notify();
    }

    void AppModel::showTag (const juce::File& f)
    {
        if (isBusy())
            return;
        if (auto tag = readTag (f))
            setStatus (describe (tag->bpm, tag->key), StatusKind::info);
    }

    void AppModel::jobFinished (bool wasDownload)
    {
        if (wasDownload)
            downloadQueued = false;
        pendingJobs = juce::jmax (0, pendingJobs - 1);
        if (pendingJobs == 0)
        {
            activity = Activity::idle;
            if (statusKind != StatusKind::success)
                progress = 0.0f;
        }
        notify();
    }

    void AppModel::stateDirty()
    {
        juce::ValueTree root (kStateRoot);
        root.setProperty (kFormatProp, format, nullptr);
        root.setProperty (kSoundProp,  soundOn, nullptr);
        root.setProperty (kUrlProp,    urlDraft, nullptr);

        juce::ValueTree list (kFilesNode);
        const int cap = juce::jmin (files.size(), 200);
        for (int i = 0; i < cap; ++i)
        {
            juce::ValueTree item (kFileNode);
            item.setProperty (kPathProp, files[i].getFullPathName(), nullptr);
            list.addChild (item, -1, nullptr);
        }
        root.addChild (list, -1, nullptr);

        juce::MemoryOutputStream mos;
        root.writeToStream (mos);

        const juce::ScopedLock sl (stateLock);
        cachedState.replaceAll (mos.getData(), mos.getDataSize());
    }

    void AppModel::getState (juce::MemoryBlock& dest)
    {
        const juce::ScopedLock sl (stateLock);
        dest.replaceAll (cachedState.getData(), cachedState.getSize());
    }

    void AppModel::setState (const void* data, int size)
    {
        if (data == nullptr || size <= 0)
            return;
        auto tree = juce::ValueTree::readFromData (data, (size_t) size);
        if (! tree.isValid() || tree.getType() != kStateRoot)
            return;

        {
            const juce::ScopedLock sl (stateLock);
            cachedState.replaceAll (data, (size_t) size);
        }

        if (juce::MessageManager::getInstance()->isThisTheMessageThread())
        {
            applyState (tree);
        }
        else
        {
            post ([tree] (AppModel& m) { m.applyState (tree); });
        }
    }

    void AppModel::applyState (const juce::ValueTree& tree)
    {
        auto f = tree.getProperty (kFormatProp, "mp3").toString();
        if (f == "mp3" || f == "wav")
            format = f;
        soundOn  = (bool) tree.getProperty (kSoundProp, false);
        urlDraft = tree.getProperty (kUrlProp, "").toString();

        juce::Array<juce::File> restored;
        auto list = tree.getChildWithName (kFilesNode);
        for (int i = 0; i < list.getNumChildren(); ++i)
        {
            juce::File file (list.getChild (i).getProperty (kPathProp, "").toString());
            if (file.existsAsFile() && ! restored.contains (file))
                restored.add (file);
        }

        // Giữ thêm các file mới hơn có trên đĩa
        for (auto& df : scanOutputDir())
            if (! restored.contains (df))
                restored.add (df);

        files = std::move (restored);
        stateDirty();
        emit (ModelEvent::filesChanged);
        notify();
    }
}
