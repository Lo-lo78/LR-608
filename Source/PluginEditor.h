// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include <array>
#include <functional>
#include <utility>
#include "PluginProcessor.h"
#include "MouseUI.h"
#include "IncrementalParameterSearch.h"
#include "ParameterKeyboardTheme.h"
#include "EngineThemePreferences.h"
#include "ShortcutEditorPanel.h"
#include "AccessibleCommandMenu.h"


class LR608AboutTextEditor final : public juce::TextEditor
{
public:
    using KeyHandler = std::function<bool(const juce::KeyPress&)>;

    explicit LR608AboutTextEditor(const juce::String& name)
        : juce::TextEditor(name) {}

    void setKeyHandler(KeyHandler handlerToUse) { keyHandler = std::move(handlerToUse); }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (keyHandler && keyHandler(key))
            return true;
        return juce::TextEditor::keyPressed(key);
    }

private:
    KeyHandler keyHandler;
};

// Focus-owning controls forward configurable commands before JUCE consumes them.
class LR608ParameterComboBox final : public juce::ComboBox
{
public:
    using Shortcut = std::function<bool(const juce::KeyPress&, juce::Component*)>;
    void setShortcutHandler(Shortcut fn) { shortcut = std::move(fn); }
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (shortcut && shortcut(key, this)) return true;
        return juce::ComboBox::keyPressed(key);
    }
private:
    Shortcut shortcut;
};

class LR608ValueSlider final : public juce::Slider
{
public:
    using Shortcut = std::function<bool(const juce::KeyPress&, juce::Component*)>;
    void setShortcutHandler(Shortcut fn) { shortcut = std::move(fn); }
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (shortcut && shortcut(key, this)) return true;
        return juce::Slider::keyPressed(key);
    }
private:
    Shortcut shortcut;
};

class LR608ValueButton final : public juce::TextButton
{
public:
    explicit LR608ValueButton(const juce::String& name) : juce::TextButton(name) {}
    using Shortcut = std::function<bool(const juce::KeyPress&, juce::Component*)>;
    void setShortcutHandler(Shortcut fn) { shortcut = std::move(fn); }
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (shortcut && shortcut(key, this)) return true;
        return juce::TextButton::keyPressed(key);
    }
private:
    Shortcut shortcut;
};

class LR608AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::KeyListener,
                                         private juce::ListBoxModel,
                                         private juce::AsyncUpdater,
                                         private juce::Timer,
                                         private juce::FocusChangeListener
{
public:
    explicit LR608AudioProcessorEditor (LR608AudioProcessor&);
    ~LR608AudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void focusGained (FocusChangeType) override;
    void mouseDown(const juce::MouseEvent&) override;
    void globalFocusChanged (juce::Component*) override;
    void visibilityChanged() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    struct SlotReportModel;
    class PresetFolderTreeItem;
    class DesignSurface final : public juce::Component
    {
    public:
        std::function<void(juce::Graphics&)> draw;
        void paint(juce::Graphics& g) override { if(draw)draw(g); }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return createIgnoredAccessibilityHandler(*this); }
    };
    DesignSurface designSurface;
    DesignSurface overlayShade; // visual-only opaque modal backdrop
    void paintDesign(juce::Graphics&);
    float requestedUiZoom=1.0f;
    juce::TextButton zoom50{"50%"},zoom75{"75%"},zoom100{"100%"},zoom125{"125%"};
    void applyZoom(float);
    void refreshZoomButtons(float);
    juce::TreeView presetFolderTree { "Preset folders" };
    std::unique_ptr<PresetFolderTreeItem> presetFolderTreeRoot;
    void refreshFolderTree();
    void selectFolderInTree(const juce::File&);
    void navigatePresetFolder(const juce::File&);
    juce::TextButton mouseFiles{"Sound / Layer"}, mouseResetSound{"Reset Sound"};
    std::unique_ptr<juce::FileChooser> soundFileChooser;
    bool soundFileDialogOpen=false;
    void showFileMenu(bool keyboard = false);
    lr608::ui::AccessibleCommandMenu accessibleMenu;
    void showCommandMenu(const juce::String&,juce::PopupMenu&,juce::Component*,bool,std::function<void(int)>,int initialRow=0);
    void showAccessibleConfirmation(const juce::String&,const juce::String&,const juce::String&,std::function<void(int)>);
    bool applyShortcutSettings(const lr608::shortcuts::Settings&);
    void chooseShortcutFile(bool saving, const lr608::shortcuts::Settings&, bool fromEditor);
    void changeShortcutState(int action);
    void resetSoundToBaseline();
    void copyParameterValue(juce::Component* focus = nullptr);
    int selectedSlotMidiNote() const;
    void chooseSoundLayerFile(bool isLayer,bool saving);
    void importSoundLayerFile(const juce::File&,bool,int);

    struct SlotReportEntry { juce::String text; int destinationSlot=-1; };
    LR608AudioProcessor& processor;
    std::unique_ptr<juce::LookAndFeel_V4> visualLookAndFeel;
    std::unique_ptr<juce::LookAndFeel_V4> shortcutLookAndFeel;
    std::unique_ptr<juce::LookAndFeel_V4> helpMenuLookAndFeel;
    std::unique_ptr<lr608::ui::KnobGrid> knobGrid;
    juce::TextButton mouseSound { "Sound" }, mouseFx { "FX" }, mouseGlobal { "Global" };
    juce::TextButton mouseAudition { "Audition" }, mouseRename { "Rename" };
    juce::TextButton mousePresets { "Presets" }, mouseSave { "Save kit" }, mouseActions { "Actions" };
    juce::String mouseGridContext;
    bool mouseParameterSelecting = false;
    bool parameterAttachmentChanging = false;
    bool mousePopupOpen = false;
    void restoreMenuFocus(juce::Component*);
    void refreshMouseGrid();
    void selectMouseParameter(const juce::String&);
    void restoreMouseGridFocus();
    bool mouseInteractionActive() const;
    void refreshMouseMode();
    void showMouseActions(bool keyboard = false);
    juce::Label title;
    juce::Label status;
    juce::ComboBox pageSelector;
    LR608ParameterComboBox slotGridSelector; // Alt+D: one accessible parameter grid, like Alt+L
    juce::ComboBox slotSelector;
    juce::ComboBox engineSelector;
    juce::ComboBox layerSelector;
    juce::ComboBox noteSelector;
    juce::ComboBox chokeTriggerSelector;
    juce::ComboBox chokeTargetSelector;
    juce::ComboBox rollDivisionSelector;
    juce::ComboBox rollShuffleSelector;
    juce::ComboBox rollReductionSelector;
    juce::ComboBox outputSelector;
    LR608ValueButton slotValue { "Value" }; // non-numeric value focus for Alt+D
    LR608ParameterComboBox parameterSelector;
    LR608ValueSlider parameterValue;
    lr608::shortcuts::Settings shortcutSettings = lr608::shortcuts::Settings::load();
    lr608::shortcuts::EditorPanel shortcutEditor;
    juce::String activeThemeKey;
    bool keyboardTheme = false, themeKeyDown = false;
    juce::String themeKey() const;
    void refreshTheme();
    void toggleKeyboardTheme();
    void refreshShortcutHints();
    void openShortcutEditor();
    void closeShortcutEditor();
    juce::TextButton reset { "Reset parameter" };
    juce::TextButton initialize { "Initialize" };
    juce::TextButton clearSlots { "Clear All Slots" };
    juce::TextButton previousPreset { "Previous preset" };
    juce::TextButton nextPreset { "Next preset" };
    juce::TextButton loadPreset { "Browser" };
    juce::TextButton savePreset { "Save Preset" };
    juce::TextButton help { "Help" };
    LR608AboutTextEditor aboutInfo { "About LR-608" };
    juce::TextButton aboutProject { "Project" };
    juce::TextButton aboutContact { "Contact" };
    juce::TextButton aboutClose { "Close" };
    bool aboutOpen = false;
    juce::Component::SafePointer<juce::Component> aboutReturnFocus;
    juce::Label presetBrowserPath;
    lr608::shortcuts::CommandList presetBrowser { "Preset browser", this };
    juce::TextButton presetBrowserBack { "Back" };
    juce::TextButton presetBrowserClose { "Close" };
    juce::Label presetDeleteLabel;
    juce::TextButton presetDeleteYes { "Yes" };
    juce::TextButton presetDeleteNo { "No" };
    juce::Label presetSaveLabel;
    juce::TextEditor presetSaveName;
    juce::TextButton presetSaveConfirm { "Save" };
    juce::TextButton presetSaveCancel { "Close" };
    juce::Label presetOverwriteLabel;
    juce::TextButton presetOverwriteYes { "Yes" };
    juce::TextButton presetOverwriteNo { "No" };
    juce::TextButton presetOverwriteClose { "Close" };
    juce::Label slotNameLabel;
    juce::TextEditor slotNameEditor;
    juce::TextButton slotNameConfirm { "Save name" };
    juce::TextButton slotNameCancel { "Close" };
    juce::Label slotReportSummary;
    juce::Label slotReportFilledLabel;
    juce::Label slotReportEmptyLabel;
    std::unique_ptr<SlotReportModel> slotReportFilledModel;
    std::unique_ptr<SlotReportModel> slotReportEmptyModel;
    juce::ListBox slotReportFilled { "Filled Slots" };
    juce::ListBox slotReportEmpty { "Empty Slots" };
    juce::TextButton slotReportClose { "Close" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::vector<int> visibleCatalogIndices;
    std::vector<juce::String> visibleNames;
    lr608::IncrementalParameterSearch parameterSearch;
    lr608::IncrementalParameterSearch slotParameterSearch;
    std::vector<lr608::PresetManager::BrowserEntry> presetBrowserEntries;
    juce::File presetBrowserDirectory;
    juce::File presetBrowserPreviewFile;
    lr608::PresetManager::PatchSnapshot presetBrowserOriginalPatch;
    bool presetBrowserAtRoots=false;
    bool presetBrowserOpen=false,presetBrowserHasPreview=false,suppressPresetBrowserAnnouncement=false;
    bool presetDeleteConfirmationOpen=false,presetDeleteChoiceYes=false;
    bool presetSaveOpen=false,presetOverwriteConfirmationOpen=false,presetSaveFromBrowser=false;
    bool slotNameEditorOpen=false;
    bool slotReportOpen=false;
    bool midiKeyboardModeEnabled=false;
    int midiEditingNote=-1;
    std::array<int,128> midiCycleSlots{};
    juce::File presetOverwriteFile;
    juce::File presetSaveReturnFile;
    juce::File presetDeleteFile;
    juce::Component* presetBrowserReturnFocus = nullptr;
    int presetBrowserReturnSlot = 0;
    int presetBrowserReturnColumn = 0;
    int presetBrowserReturnGridIndex = 0;
    bool presetBrowserReturnFxPage = false;
    bool presetBrowserReturnWasInGrid = false;
    int accessibilityFocusArea = 0;
    unsigned focusAnnouncementSerial = 0;
    void announceGridEntry();
    juce::Component& mainFocusFallback();
    juce::Component::SafePointer<juce::Component> presetSaveReturnFocus, shortcutReturnFocus, slotNameReturnFocus, slotReportReturnFocus;
    int presetDeleteRow=0;
    int stepWidthIndex = 0;
    int selectedSlot = 0;
    int selectedSlotColumn = 0;
    std::array<int, lr608::slotCount> rememberedGridIndices {};
    std::array<int, lr608::slotCount> rememberedFxGridIndices {};
    int globalGridIndex = 0;
    int gridRowsPerColumn = 8;
    bool updatingSlotBar = false;
    bool globalOpen = false;
    bool slotFxPage = false;
    bool positionWasInGrid = false;
    int positionBeforeGlobalColumn = 0;
    int positionBeforeGlobalSlot = 0;
    std::vector<std::pair<juce::String, float>> globalSnapshot;
    bool initialFocusTransferPending = false;
    int initialFocusTransferAttempts = 0;
    juce::Component* pendingShortcutFocusTarget = nullptr;
    std::uint64_t lastMidiNavigationEvent = 0;
    double lastSlotReportShortcutMs = 0.0;
    std::vector<SlotReportEntry> slotReportFilledEntries;
    std::vector<SlotReportEntry> slotReportEmptyEntries;

    void updateParameterList();
    void syncSlotBar (bool updateGrid, bool notifyGrid = true);
    void addLayerFromSelector();
    void changeSlotBarValue (int direction, bool pageStep, bool boundary, bool maximum);
    void moveInSlotGrid (int rowDelta, int columnDelta);
    void focusSlotValueAndAnnounce();
    void updateSlotValueLabel();
    bool selectNextSlotParameterStartingWith (juce::juce_wchar, bool backwards);
    void focusSlotColumn (int);
    void refreshSlotGridLabels();
    void saveUiPosition (bool inGrid);
    void openGlobal();
    void closeGlobal (bool accept);
    void selectParameter();
    void updateParameterLabel();
    // LSampler-24-style REAPER envelope ACTIVE toggle and compact NVDA marker.
    juce::AudioProcessorParameter* selectedSlotAutomationParameter() const;
    juce::AudioProcessorParameter* selectedGridAutomationParameter() const;
    int getHostAutomationEnvelopeState(juce::AudioProcessorParameter*) const;
    bool toggleHostAutomationEnvelope(juce::AudioProcessorParameter*, juce::Component*);
    void syncSlotAutomationIndicator(bool forceQuery = false);
    void syncGridAutomationIndicator(bool forceQuery = false);
    juce::String selectedSlotAutomationLine() const;
    juce::String selectedGridAutomationLine() const;
    juce::AudioProcessorParameter* observedSlotAutomationParameter = nullptr;
    juce::AudioProcessorParameter* observedGridAutomationParameter = nullptr;
    int observedSlotAutomationState = -1;
    int observedGridAutomationState = -1;
    unsigned automationRefreshTicks = 0;
    void selectRelativePage (int);
    void selectPageByInitial (juce::juce_wchar);
    void announcePage();
    void toggleSlotParameterPage();
    int currentGridRows() const;
    void adjustGridRows (int delta);
    void announce (const juce::String&);
    void announceMidiNavigation (const juce::String&);
    void resetSelected();
    void initializeAll();
    void clearAllSlots();
    void moveInGrid (int rowDelta, int columnDelta);
    bool selectNextParameterStartingWith (juce::juce_wchar, bool backwards = false);
    void setListIndex (int, bool notifyAccessibility = true);
    void changeStepWidth (int);
    void changeValue (int direction, bool pageStep);
    void setValueBoundary (bool maximum);
    void focusValueAndAnnounce();
    void copyMidiKey(bool cut, int explicitNote = -1);
    void pasteMidiKey(int explicitNote = -1);
    void clearCurrentMidiLayer(int explicitNote = -1);
    void clearMidiKey(int explicitNote = -1);
    void toggleMidiKeyboardMode();
    bool requireMidiKeyboardMode();
    void changePreset (int direction);
    void refreshAfterPresetChange();
    void refreshSlotNames();
    juce::String slotDisplayName(int) const;
    void showSlotNameEditor();
    void closeSlotNameEditor();
    void commitSlotName();
    void handleSlotReportShortcut();
    void refreshSlotReport();
    void openSlotReport();
    void closeSlotReport(bool selectedEntry=false);
    void activateSlotReportEntry(bool filled,int row);
    void announceSlotReportEntry(bool filled,int row);
    void setMainControlsEnabled(bool);
    void togglePresetBrowser();
    void openPresetBrowser();
    void closePresetBrowser(bool focusParameterGrid=false,bool restoreOriginalPatch=true);
    void refreshPresetBrowser(int selectedRow=0);
    void focusPresetBrowserAndAnnounce();
    void selectPresetBrowserRow(int);
    void announcePresetBrowserRow(int,bool);
    bool previewPresetBrowserRow(int);
    void activatePresetBrowserRow(int);
    void goToParentPresetFolder();
    void showPresetDeleteConfirmation();
    void setPresetDeleteChoice(bool);
    void dismissPresetDeleteConfirmation();
    void confirmPresetDelete();
    void showPresetSave();
    void closePresetSave();
    void commitPresetSave();
    void showPresetOverwriteConfirmation(const juce::File&);
    void dismissPresetOverwriteConfirmation();
    void confirmPresetOverwrite();
    void showHelpLanguageMenu(bool keyboard = false);
    void openHelp(const juce::String&);
    void openAbout();
    void closeAbout();
    void openProjectPage();
    void openContactEmail();
    bool navigateAboutText(const juce::KeyPress&);
    void handleContextualParameterChange (juce::StringRef id);
    void scheduleInitialFocusTransfer();
    void performInitialFocusTransfer();
    void requestShortcutFocus (juce::Component&);
    void handleAsyncUpdate() override;
    void timerCallback() override;
    juce::String currentFocusValueAnnouncement() const;
    int getNumRows() override;
    void paintListBoxItem(int,juce::Graphics&,int,int,bool) override;
    juce::String getNameForRow(int) override;
    void selectedRowsChanged(int) override;
    void returnKeyPressed(int) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    bool dispatchShortcutKey(const juce::KeyPress&, juce::Component*, const char* forcedID);
    unsigned midiShortcutScope() const;
    void syncMidiShortcutMode(bool force=false);
    void drainMidiShortcuts();
    void dispatchMidiShortcut(int row);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LR608AudioProcessorEditor)
};
