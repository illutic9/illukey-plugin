#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "core/UpdateChecker.h"
#include "ui/PixelGfx.h"
#include "ui/Mascot.h"
#include "ui/Widgets.h"
#include "ui/Inventory.h"
#include "ui/KeyShiftPanel.h"
#include "ui/StatusBox.h"
#include "ui/Overlays.h"
#include <vector>

class IllukeyAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          public juce::FileDragAndDropTarget,
                                          public juce::DragAndDropContainer,
                                          private illukey::AppModel::Listener,
                                          private juce::Timer
{
public:
    explicit IllukeyAudioProcessorEditor (IllukeyAudioProcessor&);
    ~IllukeyAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    // juce::FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    /** Dùng cho devtool chụp UI ở các trạng thái khác nhau. */
    void setPreviewState (illukey::MascotState ms, bool showDonate = false, bool showKeyTab = false, bool showFeedback = false);

private:
    void modelChanged() override;
    void modelEvent (illukey::ModelEvent e) override;
    void timerCallback() override;

    void syncFromModel();
    void updateMascotState();
    void setActiveTab (int tabIndex);
    void openFilePicker();
    void openOutputDirPicker();
    void triggerDownload();
    void triggerSelfUpdate();
    void triggerScanSelected();
    void triggerScaleBpm (double factor);
    void spawnCoinEffect();

    illukey::AppModel& model;

    // UI widgets
    illukey::PixelButton       tabMainBtn;
    illukey::PixelButton       tabKeyBtn;
    illukey::PixelUrlInput     urlInput;
    illukey::PixelFormatToggle fmtToggle;
    illukey::PixelButton       downloadBtn;
    illukey::PixelButton       updateBtn;
    illukey::PixelButton       sfxBtn;

    illukey::InventoryList     inventory;
    illukey::KeyShiftPanel     keyShiftPanel;

    illukey::PixelButton       pickBtn;
    illukey::PixelButton       scanBtn;
    illukey::PixelButton       halfBtn;
    illukey::PixelButton       doubleBtn;
    illukey::PixelButton       outDirBtn;
    illukey::PixelButton       folderBtn;

    illukey::HpProgressBar     hpBar;
    illukey::MascotView        mascot;
    illukey::StatusDialogueBox statusBox;

    illukey::PixelButton       feedbackBtn;
    illukey::PixelButton       donateBtn;
    illukey::PixelButton       instaBtn;

    illukey::ConfirmOverlay    confirmOverlay;
    illukey::DonateOverlay     donateOverlay;
    illukey::FeedbackOverlay   feedbackOverlay;

    std::unique_ptr<juce::FileChooser> fileChooser;

    // Hiệu ứng nền sao/ô vuông pixel trôi chậm
    struct Star
    {
        float x = 0.0f;
        float y = 0.0f;
        float speed = 0.3f;
        int size = 2;
        bool bright = false;
    };
    std::vector<Star> stars;

    // Hiệu ứng đồng xu bay lên khi dò xong
    struct CoinPop
    {
        int x = 0;
        int y = 0;
        int life = 0;
    };
    std::vector<CoinPop> coins;

    int happyHoldTicks = 0;
    int errorHoldTicks = 0;
    int activeTab = 0; // 0 = Dò BPM/Key, 1 = Chuyển tông
    bool previewLock = false;
    bool updatingPlugin = false;
    illukey::UpdateInfo latestUpdateInfo;
    juce::String updateVersionLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IllukeyAudioProcessorEditor)
};
