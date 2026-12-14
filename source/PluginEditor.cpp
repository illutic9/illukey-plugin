#include "PluginEditor.h"
#include "core/UpdateChecker.h"
#include "ui/SystemBlip.h"

using namespace illukey;

IllukeyAudioProcessorEditor::IllukeyAudioProcessorEditor (IllukeyAudioProcessor& p)
    : AudioProcessorEditor (&p),
      model (p.getModel()),
      tabMainBtn  (U8 ("DÒ BPM/KEY"), true),
      tabKeyBtn   (U8 ("CHUYỂN TÔNG"), false),
      downloadBtn (U8 ("TẢI"), true),
      updateBtn   (U8 ("Cập nhật"), true),
      sfxBtn      ("SFX", false),
      pickBtn     (U8 ("CHỌN FILE"), false),
      scanBtn     (U8 ("DÒ BPM/KEY"), false),
      halfBtn     (U8 ("BPM ÷2"), false),
      doubleBtn   ("BPM x2", false),
      outDirBtn   (U8 ("NƠI LƯU"), false),
      folderBtn   (U8 ("MỞ"), false),
      feedbackBtn (U8 ("GÓP Ý"), false),
      donateBtn   ("DONATE", false),
      instaBtn    ("", false)
{
    // Kích thước cố định 640x480 logic, không cho kéo giãn
    setResizable (false, false);
    setSize (px::kWinW, px::kWinH);

    // Khởi tạo sao/ô vuông pixel nền trôi chậm (deterministic seed)
    juce::Random rng (1337);
    stars.reserve (24);
    for (int i = 0; i < 24; ++i)
    {
        Star s;
        s.x      = (float) rng.nextInt (px::kWinW);
        s.y      = (float) rng.nextInt (px::kWinH);
        s.speed  = 0.2f + rng.nextFloat() * 0.45f;
        s.size   = (i % 4 == 0) ? 4 : 2;
        s.bright = (i % 5 == 0);
        stars.push_back (s);
    }

    // Cấu hình nút
    tabMainBtn.setFontSize (16.0f);
    tabKeyBtn.setFontSize (16.0f);
    downloadBtn.setFontSize (19.0f);
    updateBtn.setUseLogoFont (false);
    updateBtn.setFontSize (16.0f);
    updateBtn.setVisible (false);
    sfxBtn.setUseLogoFont (true);
    sfxBtn.setFontSize (7.0f);
    sfxBtn.setIcon (&px::iconSpeaker (model.soundOn), 1);

    pickBtn.setFontSize (16.0f);
    scanBtn.setFontSize (16.0f);
    halfBtn.setFontSize (16.0f);
    doubleBtn.setFontSize (16.0f);
    outDirBtn.setFontSize (16.0f);
    outDirBtn.setTooltip (U8 ("Đổi thư mục lưu nhạc (hiện tại: ") + outputDir().getFullPathName() + ")");
    folderBtn.setFontSize (16.0f);
    folderBtn.setIcon (&px::iconFolder(), 1);
    folderBtn.setTooltip (U8 ("Mở thư mục: ") + outputDir().getFullPathName());

    feedbackBtn.setFontSize (16.0f);

    donateBtn.setUseLogoFont (true);
    donateBtn.setFontSize (7.5f);
    donateBtn.setIcon (&px::iconHeart(), 1);

    instaBtn.setIcon (&px::iconInstagram(), 0);
    instaBtn.setTooltip (kInstagramUrl);

    // Kết nối sự kiện
    tabMainBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        setActiveTab (0);
    };
    tabKeyBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        setActiveTab (1);
    };
    keyShiftPanel.onClickSound = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
    };
    urlInput.onReturn = [this]() { triggerDownload(); };
    fmtToggle.onChange = [this] (const juce::String& f)
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        model.setFormat (f);
    };
    downloadBtn.onClick = [this]() { triggerDownload(); };
    updateBtn.onClick = [this]() { triggerSelfUpdate(); };

    sfxBtn.onClick = [this]()
    {
        const bool next = ! model.soundOn;
        model.setSoundOn (next);
        sfxBtn.setIcon (&px::iconSpeaker (next), 1);
        playSystemBlip (BlipKind::click, next);
    };

    inventory.onSelectionChanged = [this] (const juce::Array<juce::File>& sel, const juce::File& cur)
    {
        model.setSelection (sel, cur);
    };
    inventory.onRowClicked = [this] (const juce::File& f)
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        model.showTag (f);
    };
    inventory.onExternalDragStarted = [this] (int count)
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        model.setStatus (U8 ("Đang kéo ") + juce::String (count) + U8 (" file ra DAW..."), StatusKind::info);
    };

    pickBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        openFilePicker();
    };
    scanBtn.onClick   = [this]() { triggerScanSelected(); };
    halfBtn.onClick   = [this]() { triggerScaleBpm (0.5); };
    doubleBtn.onClick = [this]() { triggerScaleBpm (2.0); };
    outDirBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        openOutputDirPicker();
    };
    folderBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        auto dir = outputDir();
        dir.createDirectory();
        dir.revealToUser();
    };

    feedbackBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        feedbackOverlay.show();
    };
    feedbackOverlay.onClickSound = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
    };
    donateBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        donateOverlay.show();
    };
    instaBtn.onClick = [this]()
    {
        playSystemBlip (BlipKind::click, model.soundOn);
        juce::URL (kInstagramUrl).launchInDefaultBrowser();
    };

    addAndMakeVisible (tabMainBtn);
    addAndMakeVisible (tabKeyBtn);
    addAndMakeVisible (urlInput);
    addAndMakeVisible (fmtToggle);
    addAndMakeVisible (downloadBtn);
    addChildComponent (updateBtn);
    addAndMakeVisible (sfxBtn);
    addAndMakeVisible (inventory);
    addChildComponent (keyShiftPanel);
    addAndMakeVisible (pickBtn);
    addAndMakeVisible (scanBtn);
    addAndMakeVisible (halfBtn);
    addAndMakeVisible (doubleBtn);
    addAndMakeVisible (outDirBtn);
    addAndMakeVisible (folderBtn);
    addAndMakeVisible (hpBar);
    addAndMakeVisible (mascot);
    addAndMakeVisible (statusBox);
    addAndMakeVisible (feedbackBtn);
    addAndMakeVisible (donateBtn);
    addAndMakeVisible (instaBtn);

    addChildComponent (confirmOverlay);
    addChildComponent (donateOverlay);
    addChildComponent (feedbackOverlay);

    model.addListener (this);
    syncFromModel();

    if (model.urlDraft.isNotEmpty())
        urlInput.setText (model.urlDraft);

    // Kiểm tra bản cập nhật ngầm từ version.json trên GitHub (không chặn UI/audio)
    juce::Component::SafePointer<IllukeyAudioProcessorEditor> safeEd (this);
    checkForUpdatesAsync ([safeEd] (const UpdateInfo& info)
    {
        auto* self = safeEd.getComponent();
        if (self == nullptr)
            return;
        if (info.available)
        {
            self->latestUpdateInfo = info;
            auto shortVer = info.latestVersion.endsWith (".0")
                                ? info.latestVersion.dropLastCharacters (2)
                                : info.latestVersion;
            self->updateVersionLabel = shortVer.isNotEmpty() ? ("v" + shortVer) : U8 ("bản vá");
            self->updateBtn.setButtonText (
                info.needPluginUpdate ? (U8 ("Cập nhật v") + shortVer) : U8 ("Cập nhật mới"));
            self->updateBtn.setTooltip (info.message.isNotEmpty()
                                            ? info.message
                                            : (U8 ("Bấm để cập nhật nhanh ") + self->updateVersionLabel));
            self->updateBtn.setVisible (true);
            if (! self->model.isBusy() && self->model.getStatusKind() != StatusKind::error)
            {
                auto msg = info.message.isNotEmpty()
                               ? info.message
                               : (U8 ("Có bản cập nhật mới! Bấm nút góc trên để cập nhật nhanh."));
                self->model.setStatus (msg, StatusKind::info);
            }
        }
        else if (info.notice.isNotEmpty() && ! self->model.isBusy()
                 && self->model.getStatusKind() != StatusKind::error)
        {
            self->model.setStatus (info.notice, StatusKind::info);
        }
    });

    startTimerHz (10);
}

IllukeyAudioProcessorEditor::~IllukeyAudioProcessorEditor()
{
    stopTimer();
    model.removeListener (this);
}

void IllukeyAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (px::kBg);

    // Nền sao / ô vuông pixel trôi chậm
    for (const auto& s : stars)
    {
        g.setColour (s.bright ? px::kDarkYel : px::kSurface);
        g.fillRect ((int) s.x, (int) s.y, s.size, s.size);
    }

    // Khung thanh tiêu đề game
    auto titleBar = juce::Rectangle<int> (10, 10, px::kWinW - 20, 44);
    px::drawSteppedBox (g, titleBar, px::kSurface, px::kYellow, px::kDarkYel, 2);

    // Logo ILLUKEY pixel to + bóng 2px vàng đậm
    auto logoFont = px::fontLogo (16.0f);
    g.setFont (logoFont);
    g.setColour (px::kDarkYel);
    g.drawText ("ILLUKEY", 26, 20, 165, 26, juce::Justification::centredLeft, false);
    g.setColour (px::kYellow);
    g.drawText ("ILLUKEY", 24, 18, 165, 26, juce::Justification::centredLeft, false);

    // Khung mascot ở dưới
    auto mascotBox = juce::Rectangle<int> (10, 378, 56, 56);
    px::drawSteppedBox (g, mascotBox, px::kSurface,
                        mascot.getState() == MascotState::error ? px::kRed : px::kYellow,
                        px::kBg, 2);

    // Đường kẻ mảnh trên footer
    g.setColour (px::kDarkYel);
    g.fillRect (10, 440, px::kWinW - 20, 2);

    // Chữ "by blf.illutic" góc dưới trái
    g.setFont (px::fontLogo (8.0f));
    g.setColour (px::kYellow);
    g.drawText ("by blf.illutic", 12, 446, 220, 24, juce::Justification::centredLeft, false);

    g.setFont (px::fontVi (15.0f));
    g.setColour (px::kDarkYel);
    g.drawText ("v" ILLUKEY_VERSION_STRING, 174, 446, 120, 24,
                juce::Justification::centredLeft, false);
}

void IllukeyAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    // Hiệu ứng đồng xu pixel bay lên khi dò xong
    for (const auto& c : coins)
    {
        px::drawSprite (g, px::iconCoin (c.life / 2), c.x, c.y, 2);
    }
}

void IllukeyAudioProcessorEditor::resized()
{
    // 2 Tab chuyển màn hình + nút Cập nhật + nút SFX trên thanh tiêu đề
    tabMainBtn.setBounds (184, 18, 102, 28);
    tabKeyBtn.setBounds  (292, 18, 110, 28);
    sfxBtn.setBounds     (px::kWinW - 92, 18, 72, 28);
    updateBtn.setBounds  (px::kWinW - 226, 18, 128, 28);

    // Hàng nhập YouTube (Tab 0)
    urlInput.setBounds    (10,  62, 434, 34);
    fmtToggle.setBounds   (452, 62,  92, 34);
    downloadBtn.setBounds (552, 62,  78, 34);

    // Danh sách file (Tab 0)
    inventory.setBounds   (10, 104, px::kWinW - 20, 198);

    // Panel Chuyển Tông (Tab 1 — phủ trọn phần thân giữa)
    keyShiftPanel.setBounds (10, 62, px::kWinW - 20, 280);

    // Thanh nút công cụ (6 nút căn khít 620px: 108+6+108+6+84+6+84+6+102+6+104 = 620)
    const int yTools = 310;
    const int hTools = 32;
    pickBtn.setBounds   (10,  yTools, 108, hTools);
    scanBtn.setBounds   (124, yTools, 108, hTools);
    halfBtn.setBounds   (238, yTools,  84, hTools);
    doubleBtn.setBounds (328, yTools,  84, hTools);
    outDirBtn.setBounds (418, yTools, 102, hTools);
    folderBtn.setBounds (526, yTools, 104, hTools);

    // Thanh tiến trình kiểu HP bar
    hpBar.setBounds (10, 350, px::kWinW - 20, 20);

    // Mascot + hộp thoại RPG
    mascot.setBounds    (16, 384, 44, 44);
    statusBox.setBounds (74, 378, px::kWinW - 84, 56);

    // Footer: Góp ý + Donate + Instagram
    instaBtn.setBounds    (px::kWinW - 44,  445,  34, 28);
    donateBtn.setBounds   (px::kWinW - 154, 445, 102, 28);
    feedbackBtn.setBounds (px::kWinW - 252, 445,  90, 28);

    // Overlay phủ toàn cửa sổ
    confirmOverlay.setBounds  (getLocalBounds());
    donateOverlay.setBounds   (getLocalBounds());
    feedbackOverlay.setBounds (getLocalBounds());
}

bool IllukeyAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray&)
{
    return true;
}

void IllukeyAudioProcessorEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    inventory.setDragHovering (true);
}

void IllukeyAudioProcessorEditor::fileDragExit (const juce::StringArray&)
{
    inventory.setDragHovering (false);
}

void IllukeyAudioProcessorEditor::filesDropped (const juce::StringArray& paths, int, int)
{
    inventory.setDragHovering (false);
    playSystemBlip (BlipKind::click, model.soundOn);
    auto audio = collectAudioFiles (paths);
    model.addDropped (audio);
}

void IllukeyAudioProcessorEditor::setActiveTab (int tabIndex)
{
    activeTab = (tabIndex == 1) ? 1 : 0;
    const bool showMain = (activeTab == 0);

    tabMainBtn.setPrimary (showMain);
    tabKeyBtn.setPrimary (! showMain);

    urlInput.setVisible (showMain);
    fmtToggle.setVisible (showMain);
    downloadBtn.setVisible (showMain);
    inventory.setVisible (showMain);
    pickBtn.setVisible (showMain);
    scanBtn.setVisible (showMain);
    halfBtn.setVisible (showMain);
    doubleBtn.setVisible (showMain);
    outDirBtn.setVisible (showMain);
    folderBtn.setVisible (showMain);

    keyShiftPanel.setVisible (! showMain);

    // Khi mở tab Chuyển Tông, tự lấy tông của bài đang chọn trong Túi Đồ điền sẵn vào Sample A
    if (! showMain && model.current.existsAsFile())
    {
        if (auto tag = readTag (model.current))
            keyShiftPanel.setSourceKey (tag->key);
    }

    repaint();
}

void IllukeyAudioProcessorEditor::setPreviewState (MascotState ms, bool showDonate, bool showKeyTab, bool showFeedback)
{
    previewLock = true;
    mascot.setState (ms);
    setActiveTab (showKeyTab ? 1 : 0);
    if (showDonate)
        donateOverlay.show();
    else
        donateOverlay.dismiss();
    if (showFeedback)
        feedbackOverlay.show();
    else
        feedbackOverlay.dismiss();
    repaint();
}

void IllukeyAudioProcessorEditor::modelChanged()
{
    syncFromModel();
}

void IllukeyAudioProcessorEditor::modelEvent (ModelEvent e)
{
    switch (e)
    {
        case ModelEvent::analyzedOne:
            happyHoldTicks = 28;
            errorHoldTicks = 0;
            spawnCoinEffect();
            playSystemBlip (BlipKind::success, model.soundOn);
            break;

        case ModelEvent::downloadDone:
            urlInput.clear();
            happyHoldTicks = 32;
            errorHoldTicks = 0;
            spawnCoinEffect();
            playSystemBlip (BlipKind::success, model.soundOn);
            break;

        case ModelEvent::failed:
            errorHoldTicks = 35;
            happyHoldTicks = 0;
            playSystemBlip (BlipKind::error, model.soundOn);
            break;

        case ModelEvent::filesChanged:
            inventory.setFiles (model.getFiles());
            break;
    }
    updateMascotState();
}

void IllukeyAudioProcessorEditor::timerCallback()
{
    // Trôi sao nền chậm
    for (auto& s : stars)
    {
        s.y += s.speed;
        if (s.y >= (float) px::kWinH)
            s.y -= (float) px::kWinH;
    }

    // Animation hiệu ứng đồng xu bay lên
    for (int i = (int) coins.size() - 1; i >= 0; --i)
    {
        coins[(size_t) i].y -= 3;
        coins[(size_t) i].life += 1;
        if (coins[(size_t) i].life > 14)
            coins.erase (coins.begin() + i);
    }

    if (happyHoldTicks > 0)
    {
        --happyHoldTicks;
        if (happyHoldTicks == 0)
            updateMascotState();
    }
    if (errorHoldTicks > 0)
    {
        --errorHoldTicks;
        if (errorHoldTicks == 0)
            updateMascotState();
    }

    mascot.tick();
    statusBox.tick();
    hpBar.tick();
    inventory.tick();
    repaint();
}

void IllukeyAudioProcessorEditor::syncFromModel()
{
    inventory.setFiles (model.getFiles());
    fmtToggle.setFormat (model.format);
    sfxBtn.setIcon (&px::iconSpeaker (model.soundOn), 1);

    const bool busy = model.isBusy();
    downloadBtn.setEnabled (! busy);
    scanBtn.setEnabled (! busy && ! model.selection.isEmpty());
    const bool canScale = ! busy && model.current.existsAsFile() && readTag (model.current).has_value();
    halfBtn.setEnabled (canScale);
    doubleBtn.setEnabled (canScale);

    if (! updatingPlugin)
        hpBar.setProgress (model.getProgress(), busy, model.getStatusKind() == StatusKind::error);
    statusBox.setMessage (model.getStatus(), model.getStatusKind(), model.getStatusSerial());
    updateMascotState();
}

void IllukeyAudioProcessorEditor::updateMascotState()
{
    if (previewLock)
        return;

    if (updatingPlugin)
    {
        mascot.setState (MascotState::downloading);
        return;
    }

    switch (model.getActivity())
    {
        case Activity::downloading:
        case Activity::copying:
            mascot.setState (MascotState::downloading);
            return;
        case Activity::analyzing:
            mascot.setState (MascotState::analyzing);
            return;
        case Activity::idle:
            break;
    }

    if (errorHoldTicks > 0 || model.getStatusKind() == StatusKind::error)
        mascot.setState (MascotState::error);
    else if (happyHoldTicks > 0)
        mascot.setState (MascotState::happy);
    else
        mascot.setState (MascotState::idle);
}

void IllukeyAudioProcessorEditor::openFilePicker()
{
    auto startDir = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    fileChooser = std::make_unique<juce::FileChooser> (
        U8 ("Chọn file nhạc"), startDir, audioWildcard());

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectFiles
               | juce::FileBrowserComponent::canSelectMultipleItems;

    fileChooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        auto results = fc.getResults();
        if (! results.isEmpty())
        {
            juce::Array<juce::File> audio;
            for (const auto& f : results)
                if (isAudioFile (f))
                    audio.add (f);
            model.addDropped (audio);
        }
        fileChooser.reset();
    });
}

void IllukeyAudioProcessorEditor::openOutputDirPicker()
{
    auto startDir = outputDir();
    startDir.createDirectory();
    fileChooser = std::make_unique<juce::FileChooser> (
        U8 ("Chọn thư mục lưu file nhạc"), startDir);

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectDirectories;

    fileChooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        auto chosen = fc.getResult();
        if (chosen != juce::File())
        {
            if (setCustomOutputDir (chosen))
            {
                outDirBtn.setTooltip (U8 ("Đổi thư mục lưu nhạc (hiện tại: ") + chosen.getFullPathName() + ")");
                folderBtn.setTooltip (U8 ("Mở thư mục: ") + chosen.getFullPathName());
                model.refreshFromDisk();
                model.setStatus (U8 ("Đã đổi nơi lưu: ") + chosen.getFullPathName(), StatusKind::success);
            }
            else
            {
                model.setStatus (U8 ("Không thể lưu vào thư mục này (thiếu quyền ghi)."), StatusKind::error);
            }
        }
        fileChooser.reset();
    });
}

void IllukeyAudioProcessorEditor::triggerDownload()
{
    playSystemBlip (BlipKind::click, model.soundOn);
    model.startDownload (urlInput.getText());
}

void IllukeyAudioProcessorEditor::triggerSelfUpdate()
{
    playSystemBlip (BlipKind::click, model.soundOn);
    if (updatingPlugin || ! latestUpdateInfo.available)
        return;

    const auto verLbl = updateVersionLabel.isNotEmpty() ? updateVersionLabel : juce::String (U8 ("mới"));
    const int nDelta = (int) latestUpdateInfo.pendingFiles.size();
    const bool needBinary = latestUpdateInfo.needPluginUpdate || latestUpdateInfo.needFullRuntime;

    juce::String detail;
    if (! needBinary)
    {
        detail = U8 ("Chỉ tải ") + juce::String (nDelta)
               + U8 (" file mới/vá lỗi (giữ nguyên toàn bộ file cũ). Dùng ngay không cần tắt DAW!");
    }
    else if (! latestUpdateInfo.needFullRuntime)
    {
        detail = U8 ("Chỉ tải gói plugin nhẹ (~4 MB)")
               + (nDelta > 0 ? (U8 (" + ") + juce::String (nDelta) + U8 (" file mới")) : juce::String())
               + U8 (", giữ nguyên toàn bộ engine AI & nhạc cũ. Lưu project trước khi cập nhật nhé!");
    }
    else
    {
        detail = U8 ("Bản cập nhật này có nâng cấp runtime AI mới (~360 MB), giữ nguyên toàn bộ nhạc cũ. Tiếp tục?");
    }

    confirmOverlay.ask (
        U8 ("CẬP NHẬT ") + verLbl.toUpperCase() + "?",
        detail,
        [this, verLbl, needBinary]()
        {
            playSystemBlip (BlipKind::click, model.soundOn);
            updatingPlugin = true;
            updateBtn.setEnabled (false);
            updateBtn.setButtonText (U8 ("Đang tải..."));
            hpBar.setProgress (0.0f, true, false);
            model.setStatus (U8 ("Đang kiểm tra & tải phần thay đổi của ") + verLbl + "...", StatusKind::info);
            updateMascotState();

            juce::Component::SafePointer<IllukeyAudioProcessorEditor> safeEd (this);
            downloadAndApplyDeltaUpdateAsync (
                latestUpdateInfo,
                verLbl,
                [safeEd] (float ratio, const juce::String& statusText)
                {
                    auto* self = safeEd.getComponent();
                    if (self == nullptr)
                        return;
                    self->hpBar.setProgress (ratio, true, false);
                    self->model.setStatus (statusText, StatusKind::info);
                },
                [safeEd, verLbl, needBinary] (bool ok, const juce::String& msg)
                {
                    auto* self = safeEd.getComponent();
                    if (self == nullptr)
                        return;
                    self->updatingPlugin = false;
                    if (ok)
                    {
                        self->hpBar.setProgress (1.0f, false, false);
                        self->happyHoldTicks = 35;
                        self->spawnCoinEffect();
                        playSystemBlip (BlipKind::success, self->model.soundOn);
                        self->model.setStatus (msg, StatusKind::success);
                        if (! needBinary)
                        {
                            // Đã vá xong trực tiếp không cần cài lại -> ẩn nút Cập nhật
                            self->latestUpdateInfo.available = false;
                            self->latestUpdateInfo.pendingFiles.clear();
                            self->updateBtn.setVisible (false);
                        }
                        else
                        {
                            self->updateBtn.setEnabled (true);
                            self->updateBtn.setButtonText (U8 ("Cập nhật ") + verLbl);
                        }
                    }
                    else
                    {
                        self->updateBtn.setEnabled (true);
                        self->updateBtn.setButtonText (U8 ("Cập nhật ") + verLbl);
                        self->hpBar.setProgress (0.0f, false, true);
                        self->errorHoldTicks = 35;
                        playSystemBlip (BlipKind::error, self->model.soundOn);
                        self->model.setStatus (msg, StatusKind::error);
                    }
                    self->updateMascotState();
                });
        });
}

void IllukeyAudioProcessorEditor::triggerScanSelected()
{
    playSystemBlip (BlipKind::click, model.soundOn);
    auto err = model.checkScanSelected();
    if (err.isNotEmpty())
    {
        model.setStatus (err, StatusKind::info);
        return;
    }

    juce::StringArray paths;
    for (const auto& f : model.selection)
        paths.add (f.getFullPathName());

    confirmOverlay.ask (
        U8 ("ĐỔI TÊN FILE?"),
        U8 ("File sẽ được đổi tên theo BPM/Key mới. Project FL nào đang dùng file này sẽ báo thiếu file. Tiếp tục?"),
        [this, paths]()
        {
            playSystemBlip (BlipKind::click, model.soundOn);
            model.analyzePaths (paths);
        });
}

void IllukeyAudioProcessorEditor::triggerScaleBpm (double factor)
{
    playSystemBlip (BlipKind::click, model.soundOn);
    auto err = model.checkScale();
    if (err.isNotEmpty())
    {
        model.setStatus (err, StatusKind::info);
        return;
    }

    confirmOverlay.ask (
        U8 ("ĐỔI TÊN FILE?"),
        U8 ("File sẽ được đổi tên với BPM mới. Project FL nào đang dùng file này sẽ báo thiếu file. Tiếp tục?"),
        [this, factor]()
        {
            playSystemBlip (BlipKind::click, model.soundOn);
            model.scaleBpm (factor);
        });
}

void IllukeyAudioProcessorEditor::spawnCoinEffect()
{
    coins.push_back ({ 30, 376, 0 });
    coins.push_back ({ 48, 382, 2 });
}
