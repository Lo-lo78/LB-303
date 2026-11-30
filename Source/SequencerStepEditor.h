// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "IncrementalParameterSearch.h"
#include <array>
#include <functional>
#include <vector>
#include <set>
#include <utility>

// Keyboard-centric overlay derived from the LJuno step editor. Its 16-key
// matrix is an accessible focused Label, not 128 focusable buttons.
class SequencerStepEditor final : public juce::Label, private juce::Timer
{
public:
    explicit SequencerStepEditor (LB303AudioProcessor&);
    ~SequencerStepEditor() override;
    void open (int track, juce::Component* returnFocus);
    void close();
    bool isOpen() const noexcept { return opened; }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void refresh();
    const lb303::shortcuts::Settings* shortcutSettings = nullptr;
    std::function<void()> onShortcutScopeChanged;
    unsigned shortcutScope() const;
    bool dispatchShortcut (int row);

private:
    bool dispatchKey (const juce::KeyPress&);
    struct StepChange
    {
        int index = 0;
        lb303::SequencerStep before, after;
    };
    struct Action
    {
        int track = 0;
        int pattern = 0;
        std::vector<StepChange> changes;
        bool hasLaunch = false;
        // One undoable edit can replace ONLY the current pattern.
        bool hasWholePattern = false;
        juce::String beforePattern, afterPattern;
        int launchBefore = 1, launchAfter = 1;
    };
    LB303AudioProcessor& processor;
    juce::Component::SafePointer<juce::Component> returnControl;
    bool opened = false;
    bool suppressMicroPreview = false;
    bool midiEntryActive = false;
    bool midiEntrySpeak = false;
    unsigned int midiEntryGeneration = 0; // Invalidate pending speech on exit/restart.
    void timerCallback() override;
    void stopMidiEntry() noexcept;
    void finishMidiEntry (bool cancel);
    std::vector<StepChange> midiEntryChanges; // Original values per touched step, recorded only once.
    int midiEntryTrack = 0, midiEntryPattern = 0;
    void writeMidiStep (int pitch, int velocity, bool pause);
    void drainMidiEntry();
    int track = 0;
    int page = 0; // 0..5 step pages; 7 Delay Send; 8 Reverb Send; 6 unused
    // -1: focused musical step page; 0: Launch Step; 1/2: existing Bassline 1/2
    // Sequencer enable parameters. Keys 7/8/9 never change the step page.
    int focusedGlobalParameter = -1;
    int currentStep = 0;
    int stepAuditionMode = 0; // 0 start to current; 1 current to end (single step on key press)
    void cycleStepAuditionMode();
    void auditionStep (bool useMode);
    void announceStepPosition();
    int valueStepIndex = 0;
    int lastStepKey = -1;
    double lastPressTime = 0.0;
    std::array<bool, lb303::SequencerState::stepsPerSequence> selectedSteps {};
    std::vector<lb303::SequencerStep> clipboard;
    std::vector<Action> undoStack, redoStack;
    // Song editor uses the same Alt+Q accessible surface, but retains independent
    // per-column cursors, discontinuous selections and history.
    bool songView = false;
    std::uint64_t lastSongRevision = 0;
    std::uint64_t lastSongLoadEpoch = 0;
    bool songConfirmClear = false;
    std::array<int, 2> songCursor {{ 0, 0 }};
    std::array<std::set<int>, 2> songSelected;
    std::array<std::set<int>, 2> songShiftBaseline;
    std::array<int, 2> songShiftAnchor {{ -1, -1 }};
    std::vector<int> songClipboard;
    struct SongAction
    {
        int lane = 0;
        lb303::SongArrangement::Snapshot before, after;
        bool beforeLoop = false, afterLoop = false;
    };
    std::vector<SongAction> songUndo, songRedo;
    void renderSong();
    void announceSong (bool details = false);
    void changeSongCursor (int difference, bool shift, bool keepDiscontinuous);
    void applySongEdit (lb303::SongArrangement::Column data);
    void songUndoRedo (bool redo);
    bool handleSongKey (const juce::KeyPress&);
    bool pickerOpen = false;
    lb303::IncrementalParameterSearch pickerSearch;
    int pickerIndex = 0; // display position 0..36 (mapped to stable DSP IDs)
    std::array<int, lb303::basslineCount> lastPickerPosition {{ 0, 0 }};
    int selectedLockIndex = 0; // current step's lock slot, 0..31
    std::uint64_t lastRevision = 0;
    int lastPattern = -1;

    int pattern() const noexcept { return processor.currentPattern (static_cast<size_t> (track)); }
    lb303::SequencerState& bank() noexcept { return processor.patternBank (static_cast<size_t> (track)); }
    const lb303::SequencerState& bank() const noexcept { return processor.patternBank (static_cast<size_t> (track)); }
    juce::String pageName() const;
    juce::String valueText (int step) const;
    void announce (const juce::String&, bool preserveOrder = false);
    void announceCurrent();
    void selectStep (int inBlock);
    void selectVisibleSteps();
    std::pair<int, int> activeStepBounds() const;
    void changeBlock (int direction);
    void changeActiveRange (bool editStart, int direction);
    void changeTrack (int direction);
    void changePattern (int direction);
    void changeBpmDivision (int direction); // Ctrl+Page Up/Down, selected bassline
    void modifyValue (int direction, int amount);
    void resetCurrent();
    void toggleCurrentNote();
    void toggleCurrentLength();
    void toggleCurrentVelocity();
    void editSendState (int direction, bool focusedOnly = false);
    void editSendLevel (int direction, int amount);
    int inheritedSendLevel() const;
    std::vector<int> editingSteps() const;
    void commitAction (Action&&);
    void applyAction (const Action&, bool backwards);
    void undo (bool redo);
    void copySteps (bool cut);
    void pasteSteps();
    void copyCurrentPattern (bool cut);
    void pasteCurrentPattern();
    static juce::String makePatternSnapshot (const lb303::SequencerState&, int pattern);
    static bool restorePatternSnapshot (lb303::SequencerState&, int pattern, const juce::String&);
    void changeLaunch (int direction, int amount);
    void changeSequencerEnabled (int direction);
    void resetSequencerEnabled();
    juce::String globalParameterText() const;
    juce::String currentLockText() const;
    void openParameterPicker();
    void closeParameterPicker();
    juce::String pickerItemText (int localIndex) const;
    void renderParameterPicker();
    void announcePickerItem();
    bool handlePickerKey (const juce::KeyPress&);
    void selectPickerParameter (bool toggle);
    void editSelectedLock (int direction, int amount);
    void changeSelectedLock (int direction);
    void deleteSelectedLock (bool all);
    void resetSelectedLock();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequencerStepEditor)
};
