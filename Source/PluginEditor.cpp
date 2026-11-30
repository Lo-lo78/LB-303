// TEST2.4.63: MIDI Step Entry speech and computer-keyboard focus update; DSP unchanged.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"
#include "ScreenReaderAnnouncer.h"
#include "ParameterSearchKey.h"
#include "SequencerStepEditor.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
constexpr auto lb303Version = "0.99.9";
constexpr auto lb303ReleaseDate = "30 November 2026";
constexpr auto lb303ProjectUrl = "https://github.com/Lo-lo78/LB-303";
constexpr auto lb303ContactEmail = "vmanolo301@gmail.com";
constexpr auto lb303License = "GNU Affero General Public License v3 or later (AGPL-3.0-or-later)";

// LJuno's titled popup-window technique with LB-303's existing dark palette.
class LBHelpLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LBHelpLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff202630));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffd2ddeb));
        setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xffd2ddeb));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff395775));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }
    void preparePopupMenuWindow (juce::Component& window) override
    {
        juce::LookAndFeel_V4::preparePopupMenuWindow (window);
        window.setName ("Choose Help language");
        window.setTitle ("Choose Help language");
    }
};

// Matches LSampler-24 TEST187: only real activation/deactivation actions
// count; Show/Hide changes just the visibility of an envelope.
enum class HostEnvelopeCommand { none, show, hide, toggle, activate, deactivate };
HostEnvelopeCommand classifyHostEnvelopeItem(const juce::String& original)
{
    auto label = original.toLowerCase().trim();
    if (label.isEmpty() || label.contains("all envelope") || label.contains("all automation")
        || label.contains("tutte") || label.contains("tutti")
        || label.contains("write") || label.contains("record") || label.contains("learn")
        || label.contains("mode") || label.contains("arm") || label.contains("modulation"))
        return HostEnvelopeCommand::none;
    label = label.replace("&", "").replace("...", "").trim();
    const bool envelope = label.contains("envelope") || label.contains("automation lane")
        || label.contains("automation track") || label.contains("automation for parameter")
        || label.contains("parameter automation") || label.contains("inviluppo")
        || label.contains("corsia di automazione") || label.contains("traccia di automazione")
        || label.contains("pista de automatizaci") || label.contains("courbe d'automation")
        || label.contains("automationsspur");
    if (!envelope) return HostEnvelopeCommand::none;
    if (label.startsWith("disable ") || label.startsWith("deactivate ") || label.startsWith("bypass ")
        || label.startsWith("disattiva ")) return HostEnvelopeCommand::deactivate;
    if (label.startsWith("enable ") || label.startsWith("activate ")
        || label.startsWith("attiva ")) return HostEnvelopeCommand::activate;
    if (label.startsWith("hide ") || label.startsWith("remove ")
        || label.startsWith("nascondi ") || label.startsWith("ocultar ")
        || label.startsWith("masquer ") || label.contains(" ausblenden"))
        return HostEnvelopeCommand::hide;
    if (label.startsWith("show ") || label.startsWith("display ")
        || label.startsWith("mostra ") || label.startsWith("visualizza ")
        || label.startsWith("mostrar ") || label.startsWith("afficher ")
        || label.contains(" anzeigen")) return HostEnvelopeCommand::show;
    if (label.startsWith("toggle ") || label.startsWith("commuta ")
        || label.startsWith("attiva/disattiva ")) return HostEnvelopeCommand::toggle;
    return HostEnvelopeCommand::none;
}
constexpr int rowsPerColumn = 8;
constexpr int columnsFor (int count) { return (count + rowsPerColumn - 1) / rowsPerColumn; }
constexpr int gridGap = 7;
constexpr int valuePageStep = 40;
constexpr int stepWidths[] { 1, 5, 10, 15, 20 };
}

void LB303AudioProcessorEditor::ParameterGrid::setLineReadingMode()
{
    // As in LJuno: selected ComboBox item contains "parameter, value".
    // No persistent "Grid" prefix or repeated shortcut when reading the line.
    setTitle (juce::String());
    setDescription (juce::String());
}
void LB303AudioProcessorEditor::ParameterGrid::setEntryAccessibility()
{
    setTitle (editor.contextName() + (editor.keyboardTheme() ? ". Keyboard" : ". Grid"));
    setDescription (editor.shortcutSettings.hint ("grid"));
}
void LB303AudioProcessorEditor::ParameterGrid::focusGained (FocusChangeType cause)
{
    setEntryAccessibility();
    juce::ComboBox::focusGained (cause);
    juce::Timer::callAfterDelay (1, [safe = juce::Component::SafePointer<ParameterGrid> (this)]
    {
        if (safe != nullptr && safe->hasKeyboardFocus (true))
            if (auto* handler = safe->getAccessibilityHandler()) handler->grabFocus();
    });
    juce::Timer::callAfterDelay (220, [safe = juce::Component::SafePointer<ParameterGrid> (this)]
    {
        if (safe != nullptr) safe->setLineReadingMode();
    });
}
bool LB303AudioProcessorEditor::ParameterGrid::keyPressed (const juce::KeyPress& k)
{
    if (k.getKeyCode() == juce::KeyPress::spaceKey
        && ! editor.processor.spaceControlsSequencerPreview())
        return false; // REAPER host command, not ComboBox popup
    return editor.handleKey (k, Control::grid) || juce::ComboBox::keyPressed (k);
}

void LB303AudioProcessorEditor::ParameterValue::setLineReadingMode()
{
    const auto name = juce::String (lb303::catalog()[editor.globalIndex()].name)
        + (editor.observedAutomationState == 1 ? ", Auto" : "");
    setName (name);
    setTitle (name);
    setDescription (juce::String());
}
void LB303AudioProcessorEditor::ParameterValue::setEntryAccessibility()
{
    const auto name = juce::String (lb303::catalog()[editor.globalIndex()].name)
        + (editor.observedAutomationState == 1 ? ", Auto" : "");
    setName ("Value. " + name);
    setTitle ("Value. " + name);
    setDescription ("Tab");
}
void LB303AudioProcessorEditor::ParameterValue::focusGained (FocusChangeType cause)
{
    setEntryAccessibility();
    juce::Slider::focusGained (cause);
    juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<ParameterValue> (this)]
    {
        if (safe != nullptr) safe->setLineReadingMode();
    });
}
bool LB303AudioProcessorEditor::ParameterValue::keyPressed (const juce::KeyPress& k)
{
    if (k.getKeyCode() == juce::KeyPress::spaceKey
        && ! editor.processor.spaceControlsSequencerPreview())
        return false;
    return editor.handleKey (k, Control::value) || juce::Slider::keyPressed (k);
}

void LB303AudioProcessorEditor::NumericEdit::focusGained (FocusChangeType why)
{
    editor.syncAutomationIndicator(true);
    setTitle ("Edit. " + juce::String (lb303::catalog()[editor.globalIndex()].name)
        + (editor.observedAutomationState == 1 ? ", Auto" : ""));
    setDescription (editor.shortcutSettings.hint ("numeric"));
    juce::TextEditor::focusGained (why);
    editor.editDirty = true;
    selectAll();
    juce::Timer::callAfterDelay (1, [safe = juce::Component::SafePointer<NumericEdit> (this)]
    {
        if (safe != nullptr && safe->hasKeyboardFocus (true))
            if (auto* handler = safe->getAccessibilityHandler()) handler->grabFocus();
    });
    juce::Timer::callAfterDelay (220, [safe = juce::Component::SafePointer<NumericEdit> (this)]
    {
        if (safe != nullptr) safe->setDescription (juce::String());
    });
}
bool LB303AudioProcessorEditor::NumericEdit::keyPressed (const juce::KeyPress& k)
{
    // Handle Alt shortcuts before the TextEditor can insert a letter.
    if (k.getKeyCode() == juce::KeyPress::spaceKey
        && ! editor.processor.spaceControlsSequencerPreview())
        return false;
    return editor.handleKey (k, Control::edit) || juce::TextEditor::keyPressed (k);
}

// The physical VST3 parameter is selected by the same catalog index used for
// Grid/Value/Edit, including Bassline 1/2, Sequencer and FX. No new IDs.
juce::AudioProcessorParameter* LB303AudioProcessorEditor::selectedAutomationParameter() const
{
    if (!juce::isPositiveAndBelow(selected, currentParameterCount())) return nullptr;
    return processor.parameter(globalIndex());
}

int LB303AudioProcessorEditor::getHostAutomationEnvelopeState(juce::AudioProcessorParameter* param) const
{
    if (param == nullptr) return -1;
    if (processor.hasReaperEnvelopeApi())
        return processor.getReaperEnvelopeActive(param);
    auto* host = getHostContext();
    if (host == nullptr) return -1;
    auto contextMenu = host->getContextMenuForParameter(param);
    if (contextMenu == nullptr) return -1;
    const auto menu = contextMenu->getEquivalentPopupMenu();
    juce::PopupMenu::MenuItemIterator iterator(menu, true);
    int matches = 0, state = -1;
    while (iterator.next())
    {
        const auto& item = iterator.getItem();
        if (!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader) continue;
        const auto kind = classifyHostEnvelopeItem(item.text);
        if (kind == HostEnvelopeCommand::none) continue;
        if (++matches > 1) return -1;
        if (kind == HostEnvelopeCommand::deactivate) state = 1;
        else if (kind == HostEnvelopeCommand::activate) state = 0;
        else state = -1;
    }
    return matches == 1 ? state : -1;
}

bool LB303AudioProcessorEditor::syncAutomationIndicator(bool forceQuery)
{
    auto* param = selectedAutomationParameter();
    if (!forceQuery && param == observedAutomationParameter) return false;
    const int state = getHostAutomationEnvelopeState(param);
    if (param == observedAutomationParameter && state == observedAutomationState) return false;
    observedAutomationParameter = param;
    observedAutomationState = state;
    return true;
}

bool LB303AudioProcessorEditor::toggleHostAutomationEnvelope(juce::AudioProcessorParameter* param,
                                                               juce::Component& focused)
{
    if (param == nullptr) return false;
    bool success = false;
    if (processor.hasReaperEnvelopeApi())
    {
        success = processor.toggleReaperEnvelopeActive(param);
        if (!success)
        {
            lb303::announceToActiveScreenReader(focused, "Automation unavailable for this FX");
            return true; // Never fall back to Hide: an invisible lane can remain ACTIVE.
        }
    }
    else
    {
        auto* host = getHostContext();
        if (host == nullptr) return false;
        auto menuContext = host->getContextMenuForParameter(param);
        if (menuContext == nullptr) return false;
        const auto menu = menuContext->getEquivalentPopupMenu();
        juce::PopupMenu::MenuItemIterator iterator(menu, true);
        std::function<void()> command;
        int matches = 0;
        while (iterator.next())
        {
            const auto& item = iterator.getItem();
            if (!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader) continue;
            const auto kind = classifyHostEnvelopeItem(item.text);
            if (kind != HostEnvelopeCommand::activate && kind != HostEnvelopeCommand::deactivate) continue;
            if (++matches > 1) break;
            command = item.action;
        }
        if (matches != 1 || !command) return false;
        command(); // Execute before menuContext is destroyed.
        success = true;
    }
    if (success)
    {
        syncAutomationIndicator(true);
        refreshLabels(true);
        parameterValue.setLineReadingMode();
        numericEdit.setTitle("Edit. " + juce::String(lb303::catalog()[globalIndex()].name)
            + (observedAutomationState == 1 ? ", Auto" : ""));
        lb303::announceToActiveScreenReader(focused, labelFor(selected));
    }
    return success;
}

LB303AudioProcessorEditor::LB303AudioProcessorEditor (LB303AudioProcessor& p)
    : juce::AudioProcessorEditor (p), processor (p)
{
    // LJuno-style host entry: be a keyboard focus container, but NEVER grab
    // focus in the constructor. REAPER's FX Chain retains focus until the user
    // actually enters this plug-in. Once the root receives focus, hand it to
    // the currently remembered parameter Grid on the native UIA message loop.
    setFocusContainerType (juce::Component::FocusContainerType::keyboardFocusContainer);
    setWantsKeyboardFocus (true);
    // Restore only this processor instance's in-memory editing history.
    // The APVTS and preset snapshots must never contain these selections.
    context = juce::jlimit (0, 3, processor.editorSession.activeContext);
    for (int i = 0; i < 4; ++i)
        lastSelected[static_cast<size_t> (i)] = juce::jmax (0,
            processor.editorSession.selectedParameters[static_cast<size_t> (i)]);
    stepWidthIndex = juce::jlimit (0, 4, processor.editorSession.stepWidthIndex);
    rememberedFxGlobal = processor.editorSession.fxSelectedGlobal;
    rememberedFxColumn = juce::jlimit (0, 5, processor.editorSession.fxSelectedColumn);
    updateFxColumns();

    parameterGrid.setTextWhenNothingSelected ("Select parameter");
    parameterGrid.setWantsKeyboardFocus (true); // ensure Grid accepts arrows immediately after preset browser
    parameterGrid.setLineReadingMode();
    parameterGrid.setExplicitFocusOrder (1);
    parameterGrid.onChange = [this] { selectParameter(); };
    addAndMakeVisible (parameterGrid);

    parameterValue.setSliderStyle (juce::Slider::LinearHorizontal);
    parameterValue.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    parameterValue.setWantsKeyboardFocus (true);
    parameterValue.setExplicitFocusOrder (2);
    parameterValue.setLineReadingMode();
    parameterValue.onValueChange = [this]
    {
        if (changingParameter) return;
        refreshLabels();
        if (! numericEdit.hasKeyboardFocus (true))
        {
            numericEdit.setText (lb303::parameterText (globalIndex(),
                                                       processor.value (globalIndex())),
                                 juce::dontSendNotification);
        }
    };
    addAndMakeVisible (parameterValue);

    numericEdit.setMultiLine (false);
    numericEdit.setReturnKeyStartsNewLine (false);
    numericEdit.setInputRestrictions (32);
    numericEdit.setWantsKeyboardFocus (true);
    numericEdit.setExplicitFocusOrder (3);
    numericEdit.setTitle ("Edit");
    numericEdit.setDescription (juce::String());
    addAndMakeVisible (numericEdit);
    editShortcutsButton.setWantsKeyboardFocus (true);
    editShortcutsButton.setExplicitFocusOrder (4);
    editShortcutsButton.onClick = [this] { openShortcutEditor(); };
    editShortcutsButton.addKeyListener (this);
    addAndMakeVisible (editShortcutsButton);
    addChildComponent (shortcutEditor);
    shortcutEditor.setVisible (false);
    shortcutEditor.onSave = [this] (const lb303::shortcuts::Settings& proposed)
    {
        if (! proposed.save()) return false;
        shortcutSettings = proposed;
        shortcutSettings.publishMidi (processor.midiCommandRouter);
        syncMidiShortcutMode (true);
        themeKeyDown = false;
        updateShortcutHints();
        return true;
    };
    shortcutEditor.onClose = [this] { closeShortcutEditor(); };
    shortcutEditor.onCaptureChanged = [this] { syncMidiShortcutMode (true); };


    // Same main keyboard commands as LJuno: Alt+B browser, Alt+S save,
    // Alt+minus/plus previous/next. Preset buttons stay outside the parameter Tab cycle.
    previousPreset.onClick = [this] { changePreset (-1); };
    nextPreset.onClick = [this] { changePreset (1); };
    browserButton.onClick = [this] { openPresetBrowser (false); };
    saveButton.onClick = [this] { openPresetBrowser (true); };
    for (auto* button : { &previousPreset, &nextPreset, &browserButton, &saveButton })
    {
        button->setWantsKeyboardFocus (false);
        addAndMakeVisible (*button);
    }
    // Help and About keep their main-window shortcut dispatch.
    helpMenuLookAndFeel = std::make_unique<LBHelpLookAndFeel>();
    help.onClick = [this] { showHelpLanguageMenu(); };
    aboutButton.onClick = [this] { openAbout(); };
    for (auto* button : { &help, &aboutButton })
    {
        button->setWantsKeyboardFocus (false);
        addAndMakeVisible (*button);
    }

    updateShortcutHints();
    const auto aboutText = juce::String ("LB-303\nVersion: ") + lb303Version
        + "\nRelease date: " + lb303ReleaseDate
        + "\nNew: Keyboard theme per section and customizable shortcuts (Edit Shortcuts)"
        + "\nLicense: " + lb303License
        + "\nProject: " + lb303ProjectUrl
        + "\nContact: " + lb303ContactEmail;
    aboutInfo.setTitle ("About LB-303");
    aboutInfo.setMultiLine (true, true);
    aboutInfo.setReturnKeyStartsNewLine (false);
    aboutInfo.setReadOnly (true);
    aboutInfo.setScrollbarsShown (true);
    aboutInfo.setCaretVisible (true);
    aboutInfo.setPopupMenuEnabled (false);
    aboutInfo.setTabKeyUsedAsCharacter (false);
    aboutInfo.setText (aboutText, false);
    aboutInfo.setDescription (aboutText);
    aboutInfo.setJustification (juce::Justification::centredLeft);
    aboutInfo.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(),
                                                   18.0f, juce::Font::plain)));
    aboutInfo.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff182439));
    aboutInfo.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    aboutInfo.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xffb5c9e2));
    aboutInfo.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xffb5c9e2));
    aboutInfo.setBorder (juce::BorderSize<int> (12));
    aboutInfo.setWantsKeyboardFocus (true);
    aboutInfo.setExplicitFocusOrder (1);
    aboutInfo.setKeyHandler ([this] (const juce::KeyPress& key)
    { return handleAboutKey (key, &aboutInfo); });
    aboutInfo.onEscapeKey = [this] { closeAbout(); };
    addAndMakeVisible (aboutInfo);
    aboutInfo.setVisible (false);

    aboutProject.setButtonText (juce::String ("Project: ") + lb303ProjectUrl);
    aboutProject.setDescription ("LB-303 GitHub project URL. Press Enter to open in the default browser.");
    aboutProject.setWantsKeyboardFocus (true);
    aboutProject.setExplicitFocusOrder (2);
    aboutProject.onClick = [this] { openProjectPage(); };
    aboutProject.addKeyListener (this);
    addAndMakeVisible (aboutProject);
    aboutProject.setVisible (false);

    aboutContact.setButtonText (juce::String ("Contact: ") + lb303ContactEmail);
    aboutContact.setDescription ("LB-303 contact email. Press Enter to open the default email application.");
    aboutContact.setWantsKeyboardFocus (true);
    aboutContact.setExplicitFocusOrder (3);
    aboutContact.onClick = [this] { openContactEmail(); };
    aboutContact.addKeyListener (this);
    addAndMakeVisible (aboutContact);
    aboutContact.setVisible (false);

    aboutClose.setDescription ("Closes About. Shortcut Alt C");
    aboutClose.setWantsKeyboardFocus (true);
    aboutClose.setExplicitFocusOrder (4);
    aboutClose.onClick = [this] { closeAbout(); };
    aboutClose.addKeyListener (this);
    addAndMakeVisible (aboutClose);
    aboutClose.setVisible (false);

    presetBrowser = std::make_unique<lb303::PresetBrowser> (processor.presetManager);
    addAndMakeVisible (*presetBrowser);
    presetBrowser->setVisible (false);
    presetBrowser->onClose = [this] { focusBackFromPreset(); };
    presetBrowser->onPresetLoaded = [this] { processor.syncSelectedPatternPerformance (true); syncFxColumns(); refreshLabels (true); selectParameter(); };
    stepEditor = std::make_unique<SequencerStepEditor> (processor);
    stepEditor->shortcutSettings = &shortcutSettings;
    stepEditor->onShortcutScopeChanged = [this] { syncMidiShortcutMode(); };
    addAndMakeVisible (*stepEditor);
    stepEditor->setVisible (false);
    processor.syncSelectedPatternPerformance (true);
    loadKeyboardThemes();
    populateContext();
    // Children exist before JUCE's resize notifications (TEST1.2 crash fix).
    setResizable (true, true);
    setResizeLimits (690, 350, 1700, 1100);
    setSize (1050, 570);
    shortcutSettings.publishMidi (processor.midiCommandRouter);
    syncMidiShortcutMode (true);
    startTimerHz (8);
}
LB303AudioProcessorEditor::~LB303AudioProcessorEditor()
{
    midiShortcutTimer.stopTimer();
    processor.midiCommandRouter.setMode (0, true);
    stopTimer();
    // Closing the *whole VST3 window* stops the per-instance sequencer preview.
    // Closing the Alt+Q overlay alone must NOT stop it.
    processor.requestSequencerPreview (false);
    rememberEditorLocation();
    if (stepEditor != nullptr) { stepEditor->onShortcutScopeChanged = {}; stepEditor->close(); }
    if (presetBrowser != nullptr) { presetBrowser->onClose = {}; presetBrowser->onPresetLoaded = {}; presetBrowser->close(); }
    valueAttachment.reset();
    helpMenuLookAndFeel.reset();
}
std::unique_ptr<juce::AccessibilityHandler> LB303AudioProcessorEditor::createAccessibilityHandler()
{
    // No duplicate editor/window title in NVDA; expose the main controls.
    return createIgnoredAccessibilityHandler (*this);
}


void LB303AudioProcessorEditor::rememberEditorLocation()
{
    lastSelected[static_cast<size_t> (context)] = selected;
    processor.editorSession.activeContext = context;
    processor.editorSession.selectedParameters = lastSelected;
    processor.editorSession.fxSelectedGlobal = rememberedFxGlobal;
    processor.editorSession.fxSelectedColumn = rememberedFxColumn;
}

void LB303AudioProcessorEditor::focusGained (FocusChangeType)
{
    // Unlike the constructor, this event means REAPER has intentionally
    // transferred keyboard focus into the plug-in's root component.
    scheduleInitialFocusTransfer();
}

// Root fallback for hosts that initially focus the editor itself instead of
// the native ComboBox/Slider/Edit child. JUCE bubbles only UNHANDLED keys to
// the parent; ordinary grid keys, NVDA focus and the Alt+Q overlay are intact.
bool LB303AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (aboutOpen)
        return handleAboutKey (key, juce::Component::getCurrentlyFocusedComponent());

    if ((stepEditor != nullptr && stepEditor->isOpen())
        || (presetBrowser != nullptr && presetBrowser->active()))
        return false;

    if (! mainShortcutContext()) return false;
    const auto chord = lb303::shortcuts::fromKey (key);
    if (shortcutSettings.assigned (chord) < 0 && shortcutSettings.original (chord) < 0) return false;
    const auto control = numericEdit.hasKeyboardFocus (true) ? Control::edit
                       : parameterValue.hasKeyboardFocus (true) ? Control::value
                                                                : Control::grid;
    return handleKey (key, control);
}

void LB303AudioProcessorEditor::scheduleInitialFocusTransfer()
{
    if (initialFocusTransferPending) return;
    initialFocusTransferPending = true;
    juce::Timer::callAfterDelay (110,
        [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this)]
        {
            if (safe == nullptr) return;
            safe->initialFocusTransferPending = false;
            safe->performInitialFocusTransfer();
        });
}

void LB303AudioProcessorEditor::performInitialFocusTransfer()
{
    if (aboutOpen || shortcutEditor.isVisible()) return;
    if (! isShowing() || (presetBrowser != nullptr && presetBrowser->active())
        || (stepEditor != nullptr && stepEditor->isOpen())) return;

    // Never steal focus from Value, Edit or from the host FX Chain.
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    if (focused != nullptr && focused != this)
        return;
    auto* peer = getPeer();
    auto* handler = parameterGrid.getAccessibilityHandler();
    if (peer == nullptr || ! peer->isFocused() || handler == nullptr
        || handler->getNativeImplementation() == nullptr)
    {
        if (focused == this && ++initialFocusTransferAttempts < 8)
            scheduleInitialFocusTransfer();
        return;
    }

    initialFocusTransferAttempts = 0;
    parameterGrid.hidePopup();
    // Match Alt+L and LJuno exactly: let NVDA read the NATIVE ComboBox
    // focus event (page, Grid, control role, selected parameter/value,
    // collapsed state, shortcut). A manual notification with only
    // labelFor(selected) takes priority and hides the entry context.
    // Normal arrow navigation keeps the concise item/value announcement.
    parameterGrid.setEntryAccessibility();
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
    parameterGrid.grabKeyboardFocus();
    if (parameterGrid.hasKeyboardFocus (false))
        handler->grabFocus();
    else if (++initialFocusTransferAttempts < 8)
        scheduleInitialFocusTransfer();
}

size_t LB303AudioProcessorEditor::globalIndex (int local) const
{
    if (context == static_cast<int> (lb303::fxContextIndex))
        return visibleFxParameters.at (static_cast<size_t> (local));
    if (context < 2)
        return basslineParameterIndex (context, local);
    return lb303::sequencerParameterIndex (lb303::displayToLocal (
        static_cast<size_t> (context), static_cast<size_t> (local)));
}

size_t LB303AudioProcessorEditor::basslineParameterIndex (int lane, int local) const
{
        // TEST2.4.52: GUI-only Portamento Curve immediately follows Time/Mode.
        // Hold adds one visible row before Portamento; Curve is still a
        // GUI-only row and never a sequencer lock slot or a new host ID.
        constexpr int curveDisplayIndex = 18;
        if (local == curveDisplayIndex)
            return lb303::portamentoCurveIndex (static_cast<size_t> (lane));
        if (local > curveDisplayIndex) --local;
        // Reuse the existing, automated MIDI channel ID in each voice grid,
        // without changing voice DSP local indices or the lock picker mapping.
        if (local == lb303::voiceMidiDisplayIndex)
            return lane == 0 ? lb303::midiChannel1Index : lb303::midiChannel2Index;
        if (local == lb303::voiceMidiDisplayIndex + 1)
            return lb303::separateOutputIndex (static_cast<size_t> (lane));
        const int voiceDisplay = local > lb303::voiceMidiDisplayIndex + 1 ? local - 2 : local;
        const auto actual = lb303::displayToLocal (static_cast<size_t> (lane),
                                                   static_cast<size_t> (voiceDisplay));
        return lb303::voiceParameterGlobalIndex (static_cast<size_t> (lane), actual);
}
juce::String LB303AudioProcessorEditor::contextName() const
{
    if (context == 0) return "Bassline 1";
    if (context == 1) return "Bassline 2";
    return context == 2 ? "Sequencer" : "FX";
}
void LB303AudioProcessorEditor::updateFxColumns()
{
    // The FX grid is a filtered VIEW of stable host parameters, not a second
    // parameter layout. Do not change any AudioProcessorValueTreeState IDs.
    visibleFxParameters.clear();
    fxColumnLengths.fill (0);
    const auto add = [this] (int column, size_t global)
    {
        visibleFxParameters.push_back (global);
        ++fxColumnLengths[static_cast<size_t> (column)];
    };
    const auto addFx = [&] (int column, lb303::fx::Control which)
    { add (column, lb303::fxParameterIndex (which)); };
    const auto enabled = [&] (lb303::fx::Control which)
    { return processor.value (lb303::fxParameterIndex (which)) > 0.5f; };

    // Column 0: the output dry return is always available.
    add (0, lb303::parameterIndex (0, 31)); // historical slider032, Dry Level
    add (0, lb303::oversamplingIndex); // 1x/2x/4x, visible to NVDA as a choice
    // Columns 1 and 2: independent distortion inserts.
    addFx (1, lb303::fx::distortionType);
    if (enabled (lb303::fx::distortionType))
    {
        addFx (1, lb303::fx::distortionAmount);
        addFx (1, lb303::fx::distortionHarmonics);
    }
    addFx (2, lb303::fx::distortion2Type);
    if (enabled (lb303::fx::distortion2Type))
    {
        addFx (2, lb303::fx::distortion2Amount);
        addFx (2, lb303::fx::distortion2Harmonics);
    }
    // Column 3: chorus is absent when Off, except its On/Off control.
    addFx (3, lb303::fx::chorusOn);
    if (enabled (lb303::fx::chorusOn))
    {
        addFx (3, lb303::fx::chorusLevel);
        addFx (3, lb303::fx::chorusRate);
        addFx (3, lb303::fx::chorusWidth);
        addFx (3, lb303::fx::chorusSend1);
        addFx (3, lb303::fx::chorusSend2);
    }
    // Column 4: one delay, whose controls depend on its selected algorithm.
    addFx (4, lb303::fx::delayType);
    const int delayType = juce::jlimit (0, 2,
        juce::roundToInt (processor.value (lb303::fxParameterIndex (lb303::fx::delayType))));
    if (delayType != 0)
    {
        addFx (4, lb303::fx::delaySend1);
        addFx (4, lb303::fx::delaySend2);
        add (4, lb303::delayAccentSendIndex);
        if (delayType == 1)
        {
            // Retain original (Bassline 1) Classic IDs; slider032 is Dry Level
            // and belongs ONLY to column zero, not to the delay.
            for (size_t local = 19; local <= 30; ++local)
                add (4, lb303::parameterIndex (0, local));
            add (4, lb303::parameterIndex (0, 32));
        }
        else
        {
            for (const auto which : { lb303::fx::dualTime, lb303::fx::dualSync,
                lb303::fx::dualSpeed1, lb303::fx::dualSpeed2, lb303::fx::dualGlide,
                lb303::fx::dualFeedback1, lb303::fx::dualFeedback2,
                lb303::fx::dualTone1, lb303::fx::dualTone2,
                lb303::fx::dualSpread, lb303::fx::dualDrive })
                addFx (4, which);
        }
    }
    // Column 5: reverb type picker and only the parameters of an active type.
    addFx (5, lb303::fx::reverbType);
    if (enabled (lb303::fx::reverbType))
        for (const auto which : { lb303::fx::reverbSend1, lb303::fx::reverbSend2,
             lb303::fx::reverbPredelay, lb303::fx::reverbDecay,
             lb303::fx::reverbDamping, lb303::fx::reverbWidth,
             lb303::fx::reverbLevel })
            addFx (5, which);
    if (enabled (lb303::fx::reverbType))
    {
        add (5, lb303::reverbBassDecayIndex);
        add (5, lb303::reverbBassXoverIndex);
        add (5, lb303::reverbMotionModeIndex);
        add (5, lb303::reverbMotionDepthIndex);
        add (5, lb303::reverbMotionRateIndex);
        add (5, lb303::reverbSourcePan1Index);
        add (5, lb303::reverbSourcePan2Index);
        add (5, lb303::reverbLfoPan1Index);
        add (5, lb303::reverbLfoPan2Index);
        add (5, lb303::reverbEarlyLevelIndex);
        add (5, lb303::reverbAccentSendIndex);
        // TEST2.4.56: expose the existing automated ducking parameters
        // in the NVDA-accessible Reverb FX column (active reverb only).
        add (5, lb303::reverbDuckAmountIndex);
        add (5, lb303::reverbDuckRecoveryIndex);
    }
    // Historical fx::effectOrder deliberately absent from this view.
}

std::pair<int, int> LB303AudioProcessorEditor::fxCell (int index) const
{
    int first = 0;
    for (int col = 0; col < static_cast<int> (fxColumnLengths.size()); ++col)
    {
        const int length = fxColumnLengths[static_cast<size_t> (col)];
        if (index < first + length) return { col, index - first };
        first += length;
    }
    return { 0, 0 };
}
int LB303AudioProcessorEditor::fxCellIndex (int column, int row) const
{
    if (! juce::isPositiveAndBelow (column, static_cast<int> (fxColumnLengths.size())))
        return -1;
    const int length = fxColumnLengths[static_cast<size_t> (column)];
    if (! juce::isPositiveAndBelow (row, length)) return -1;
    int start = 0;
    for (int col = 0; col < column; ++col)
        start += fxColumnLengths[static_cast<size_t> (col)];
    return start + row;
}
void LB303AudioProcessorEditor::syncFxColumns()
{
    if (context != static_cast<int> (lb303::fxContextIndex)) return;
    const auto oldIndices = visibleFxParameters;
    const size_t previousGlobal = oldIndices.empty()
        ? lb303::parameterIndex (0, 31)
        : oldIndices[static_cast<size_t> (juce::jlimit (0, static_cast<int> (oldIndices.size()) - 1, selected))];
    const auto oldCell = fxCell (selected);
    updateFxColumns();
    if (oldIndices == visibleFxParameters) return;
    parameterSearch.reset();

    // Retain the same parameter when possible. When it becomes hidden (FX Off
    // or switched Classic/Dual), keep the selection in that column's Type picker.
    auto found = std::find (visibleFxParameters.begin(), visibleFxParameters.end(), previousGlobal);
    int nextSelected = found != visibleFxParameters.end()
        ? static_cast<int> (std::distance (visibleFxParameters.begin(), found))
        : fxCellIndex (oldCell.first, 0);
    if (nextSelected < 0) nextSelected = 0;
    selected = nextSelected;
    lastSelected[static_cast<size_t> (context)] = selected;
    changingParameter = true;
    valueAttachment.reset();
    parameterGrid.clear (juce::dontSendNotification);
    for (int i = 0; i < currentParameterCount(); ++i)
        parameterGrid.addItem (labelFor (i), i + 1);
    parameterGrid.setSelectedId (selected + 1, juce::dontSendNotification);
    changingParameter = false;
    selectParameter();
    rememberEditorLocation();
    repaint (drawnGrid);
}

void LB303AudioProcessorEditor::populateContext()
{
    parameterSearch.reset();
    changingParameter = true;
    valueAttachment.reset();
    if (context == static_cast<int> (lb303::fxContextIndex)) updateFxColumns();
    parameterGrid.clear (juce::dontSendNotification);
    selected = juce::jlimit (0, currentParameterCount() - 1,
                             lastSelected[static_cast<size_t> (context)]);
    if (context == static_cast<int> (lb303::fxContextIndex))
    {
        // Remember by global VST parameter ID rather than a shifting display
        // index; when hidden, return to that effect's Type/Off selector.
        const auto found = std::find (visibleFxParameters.begin(),
                                     visibleFxParameters.end(), rememberedFxGlobal);
        selected = found != visibleFxParameters.end()
            ? static_cast<int> (std::distance (visibleFxParameters.begin(), found))
            : juce::jmax (0, fxCellIndex (rememberedFxColumn, 0));
    }
    for (int i = 0; i < currentParameterCount(); ++i)
        parameterGrid.addItem (labelFor (i), i + 1);
    parameterGrid.setSelectedId (selected + 1, juce::dontSendNotification);
    parameterValue.setVisible (true);
    numericEdit.setVisible (true);
    changingParameter = false;
    selectParameter();
    parameterGrid.setLineReadingMode();
    repaint();
}
void LB303AudioProcessorEditor::changeContext(int direction)
{
    lastSelected[static_cast<size_t> (context)] = selected;
    // Ctrl+Tab forward, Ctrl+Shift+Tab backward, wrap across four pages.
    const int pages = static_cast<int>(lb303::basslineCount + 2);
    context = (context + (direction < 0 ? pages - 1 : 1)) % pages;
    loadKeyboardThemes();
    populateContext();
    rememberEditorLocation();
    focusControl (Control::grid, true);
    juce::Timer::callAfterDelay (50,
        [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this)]
        {
            if (safe != nullptr && safe->parameterGrid.hasKeyboardFocus (true))
                lb303::announceToActiveScreenReader (safe->parameterGrid,
                                                     safe->contextName() + (safe->keyboardTheme() ? ", Keyboard" : ""));
        });
}
juce::String LB303AudioProcessorEditor::labelFor (int index) const
{
    const auto& p = lb303::catalog()[globalIndex (index)];
    return juce::String (p.name) + ", "
         + lb303::parameterText (globalIndex (index),
                                 processor.value (globalIndex (index)))
         + ((index == selected && observedAutomationState == 1
             && observedAutomationParameter == selectedAutomationParameter()) ? ", Auto" : "");
}
void LB303AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff12161d));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 23.0f, juce::Font::bold)));
    g.drawText ("LB-303", 18, 8, 190, 34, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffb5c9e2));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain)));
    const auto hint = [this] (const char* id) { return shortcutSettings.hint (id); };
    const auto showHint = [&hint] (const char* id, const char* label) -> juce::String
    {
        const auto key = hint (id);
        return key.isEmpty() ? juce::String {} : " | " + key + ": " + label;
    };
    g.drawText (contextName() + (keyboardTheme() ? " | Keyboard" : "") + showHint ("nextSection", "Next section") + showHint ("previousSection", "Previous section"), 203, 12, getWidth() - 223, 27,
                juce::Justification::centredLeft);

    const bool fxView = context == static_cast<int> (lb303::fxContextIndex);
    const int columns = fxView ? static_cast<int> (fxColumnLengths.size())
                               : columnsFor (currentParameterCount());
    const int maxRows = fxView ? *std::max_element (fxColumnLengths.begin(), fxColumnLengths.end())
                                : rowsPerColumn;
    const int gap = fxView ? 2 : gridGap;
    const int cw = (drawnGrid.getWidth() - (columns - 1) * gap) / columns;
    const int rh = (drawnGrid.getHeight() - (maxRows - 1) * gap) / maxRows;
    if (cw > 0 && rh > 0)
    {
        for (int i = 0; i < currentParameterCount(); ++i)
        {
            const auto cell = fxView ? fxCell (i)
                                     : std::pair<int,int> { i / rowsPerColumn, i % rowsPerColumn };
            const auto col = cell.first;
            const auto row = cell.second;
            const auto bounds = juce::Rectangle<int> (drawnGrid.getX() + col * (cw + gap),
                                                       drawnGrid.getY() + row * (rh + gap), cw, rh);
            g.setColour (i == selected ? juce::Colour (0xff395775) : juce::Colour (0xff202630));
            g.fillRoundedRectangle (bounds.toFloat(), 4.0f);
            g.setColour (i == selected ? juce::Colour (0xfff0f5ff) : juce::Colour (0xffd2ddeb));
            g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(),
                fxView && maxRows > 12 ? 10.0f : 12.0f, juce::Font::plain)));
            g.drawFittedText (labelFor (i), bounds.reduced (5, 2), juce::Justification::centredLeft, 1);
        }
    }
    g.setColour (juce::Colour (0xffb5c9e2));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::plain)));
    g.drawText (juce::String ("Grid / Value / Edit / Edit Shortcuts") + showHint ("preview", "Pattern / Song") + showHint ("patternUp", "Next pattern") + showHint ("patternDown", "Previous pattern") + showHint ("transport", "Space target") + showHint ("sequencer", "Steps"),
                18, getHeight() - 26, getWidth() - 36, 18, juce::Justification::centredLeft);
}
void LB303AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18);
    area.removeFromTop (41);
    auto presetRow = area.removeFromTop (32);
    previousPreset.setBounds (presetRow.removeFromLeft (94));
    presetRow.removeFromLeft (7);
    nextPreset.setBounds (presetRow.removeFromLeft (94));
    presetRow.removeFromLeft (7);
    browserButton.setBounds (presetRow.removeFromLeft (105));
    presetRow.removeFromLeft (7);
    saveButton.setBounds (presetRow.removeFromLeft (129));
    presetRow.removeFromLeft (7);
    help.setBounds (presetRow.removeFromLeft (98));
    presetRow.removeFromLeft (7);
    aboutButton.setBounds (presetRow.removeFromLeft (98));
    area.removeFromTop (8);
    parameterGrid.setBounds (area.removeFromTop (36));
    area.removeFromTop (7);
    auto controls = area.removeFromTop (38);
    const auto editorWidth = juce::jmin (200, juce::jmax (100, controls.getWidth() / 4));
    editShortcutsButton.setBounds (controls.removeFromRight (130));
    controls.removeFromRight (9);
    numericEdit.setBounds (controls.removeFromRight (editorWidth));
    controls.removeFromRight (9);
    parameterValue.setBounds (controls);
    area.removeFromTop (14);
    area.removeFromBottom (32);
    drawnGrid = area;
    if (stepEditor != nullptr) stepEditor->setBounds (getLocalBounds().reduced (24));
    if (presetBrowser != nullptr) presetBrowser->setBounds (getLocalBounds().reduced (12));

    shortcutEditor.setBounds (getLocalBounds().reduced (16));
    // Mirror LJuno's modal About: text, project link, contact link, Close.
    auto aboutArea = getLocalBounds().withSizeKeepingCentre (
        juce::jmin (700, getWidth() - 32), juce::jmin (430, getHeight() - 32));
    auto closeArea = aboutArea.removeFromBottom (42);
    aboutArea.removeFromBottom (10);
    auto contactArea = aboutArea.removeFromBottom (38);
    aboutArea.removeFromBottom (8);
    auto projectArea = aboutArea.removeFromBottom (38);
    aboutArea.removeFromBottom (10);
    aboutInfo.setBounds (aboutArea);
    aboutProject.setBounds (projectArea);
    aboutContact.setBounds (contactArea);
    aboutClose.setBounds (closeArea.withSizeKeepingCentre (140, 36));
}
void LB303AudioProcessorEditor::mouseDown (const juce::MouseEvent& event)
{
    if (! mainShortcutContext() || ! drawnGrid.contains (event.getPosition())) return;
    const bool fxView = context == static_cast<int> (lb303::fxContextIndex);
    const int columns = fxView ? static_cast<int> (fxColumnLengths.size())
                               : columnsFor (currentParameterCount());
    const int maxRows = fxView ? *std::max_element (fxColumnLengths.begin(), fxColumnLengths.end())
                                : rowsPerColumn;
    const int gap = fxView ? 2 : gridGap;
    const auto cw = (drawnGrid.getWidth() - (columns - 1) * gap) / columns;
    const auto rh = (drawnGrid.getHeight() - (maxRows - 1) * gap) / maxRows;
    if (cw <= 0 || rh <= 0) return;
    const auto p = event.getPosition() - drawnGrid.getPosition();
    const int col = p.x / (cw + gap);
    const int row = p.y / (rh + gap);
    const int index = fxView ? fxCellIndex (col, row) : col * rowsPerColumn + row;
    if (col >= 0 && col < columns && row >= 0 && row < maxRows
        && juce::isPositiveAndBelow (index, currentParameterCount()))
    {
        changeSelection (index);
        focusControl (Control::grid);
    }
}
void LB303AudioProcessorEditor::timerCallback()
{
    syncMidiShortcutMode();
    const auto themeChord = shortcutSettings.get ("theme");
    if (themeKeyDown && (themeChord == lb303::shortcuts::disabledChord
        || ! juce::KeyPress::isKeyCurrentlyDown (themeChord.code))) themeKeyDown = false;
    editShortcutsButton.setEnabled (mainShortcutContext());
    if (shortcutEditor.isVisible()) return;
    processor.syncSelectedPatternPerformance();
    if (stepEditor != nullptr && stepEditor->isOpen()) stepEditor->refresh();
    else
    {
        syncFxColumns();
        if (++automationRefreshTicks >= 8)
        {
            automationRefreshTicks = 0;
            syncAutomationIndicator(true);
        }
        refreshLabels();
    }
}
void LB303AudioProcessorEditor::refreshLabels (bool force)
{
    // Maintain both the native ComboBox list and visible selection text. Merely
    // changing the popup's item text is NOT enough in JUCE (see LJuno TEST95).
    bool changed = false;
    for (int i = 0; i < currentParameterCount(); ++i)
    {
        const auto label = labelFor (i);
        if (force || parameterGrid.getItemText (i) != label)
        {
            parameterGrid.changeItemText (i + 1, label);
            changed = true;
        }
    }
    if (changed)
    {
        parameterGrid.setSelectedId (selected + 1, juce::dontSendNotification);
        repaint (drawnGrid);
    }
}
void LB303AudioProcessorEditor::changeSelection (int index)
{
    index = juce::jlimit (0, currentParameterCount() - 1, index);
    if (index == selected) return; // silent borders; no repeated announcements
    parameterGrid.setLineReadingMode();
    parameterGrid.setSelectedId (index + 1, juce::sendNotificationSync);
}
void LB303AudioProcessorEditor::selectParameter()
{
    processor.syncSelectedPatternPerformance();
    const int chosen = parameterGrid.getSelectedId() - 1;
    if (! juce::isPositiveAndBelow (chosen, currentParameterCount())) return;
    selected = chosen;
    lastSelected[static_cast<size_t> (context)] = chosen;
    if (context == static_cast<int> (lb303::fxContextIndex))
    {
        rememberedFxGlobal = visibleFxParameters[static_cast<size_t> (chosen)];
        rememberedFxColumn = fxCell (chosen).first;
    }
    rememberEditorLocation();
    syncAutomationIndicator(true);
    changingParameter = true;
    valueAttachment.reset();
    const auto& p = lb303::catalog()[globalIndex()];
    // Value is a real slider attached to the currently selected VST parameter.
    // The Edit field is an independent, keyboard-accessible native TextEditor.
    parameterValue.setRange (p.minimum, p.maximum, p.step);
    parameterValue.setValue (processor.value (globalIndex()), juce::dontSendNotification);
    parameterValue.setLineReadingMode();
    numericEdit.setTitle ("Edit. " + juce::String (p.name)
        + (observedAutomationState == 1 ? ", Auto" : ""));
    numericEdit.setText (lb303::parameterText (globalIndex(),
                                              processor.value (globalIndex())),
                         juce::dontSendNotification);
    editDirty = false;
    valueAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, p.id, parameterValue);
    changingParameter = false;
    refreshLabels();
    repaint (drawnGrid);
}
void LB303AudioProcessorEditor::moveInGrid (int row, int column)
{
    if (context == static_cast<int> (lb303::fxContextIndex))
    {
        const auto cell = fxCell (selected);
        const int targetCol = cell.first + column;
        if (! juce::isPositiveAndBelow (targetCol, static_cast<int> (fxColumnLengths.size())))
            return; // silent edge
        const int desiredRow = cell.second + row;
        if (column == 0 && ! juce::isPositiveAndBelow (
                                  desiredRow, fxColumnLengths[static_cast<size_t> (targetCol)]))
            return; // silent bottom/top of this effect's column
        const int target = fxCellIndex (targetCol, column == 0 ? desiredRow
            : juce::jmin (cell.second, fxColumnLengths[static_cast<size_t> (targetCol)] - 1));
        if (target >= 0) changeSelection (target);
        return;
    }
    const auto r = selected % rowsPerColumn;
    const auto target = selected + row + column * rowsPerColumn;
    if (row < 0 && r == 0) return;
    if (row > 0 && r == rowsPerColumn - 1) return;
    if (row != 0 && target / rowsPerColumn != selected / rowsPerColumn) return;
    if (juce::isPositiveAndBelow (target, currentParameterCount()))
        changeSelection (target);
}
void LB303AudioProcessorEditor::setValue (float value)
{
    if (auto* param = processor.parameter (globalIndex()))
    {
        const auto range = param->getNormalisableRange();
        const auto legal = range.snapToLegalValue (juce::jlimit (range.start, range.end, value));
        const auto original = processor.value (globalIndex());
        if (std::abs (legal - original) <= 1.0e-6f) return; // silent on limits
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (legal));
        param->endChangeGesture();
        refreshLabels (true);
        announceSelectedValueChanged();
        if (context == static_cast<int> (lb303::fxContextIndex))
            juce::Timer::callAfterDelay (1,
                [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this)]
                { if (safe != nullptr) safe->syncFxColumns(); });
    }
}
void LB303AudioProcessorEditor::announceSelectedValueChanged()
{
    // Match LJuno: report the ACTUAL parameter value after host notification,
    // regardless of whether the active editor control is Grid, Value or Edit.
    // A valueChanged event on the Value slider alone is not heard when keyboard
    // shortcuts are pressed while focus remains in the Grid (or in Edit).
    const auto text = lb303::parameterText (globalIndex(),
                                            processor.value (globalIndex()));
    if (numericEdit.hasKeyboardFocus (true))
    {
        // An Alt shortcut in Edit is a committed parameter change, not part of
        // the uncommitted text. Keep its text synchronised like LJuno does.
        numericEdit.setText (text, juce::dontSendNotification);
        numericEdit.selectAll();
        editDirty = false;
    }

    juce::Component* active = nullptr;
    if (numericEdit.hasKeyboardFocus (true)) active = &numericEdit;
    else if (parameterValue.hasKeyboardFocus (true)) active = &parameterValue;
    else if (parameterGrid.hasKeyboardFocus (true)) active = &parameterGrid;
    if (active == nullptr) active = &parameterGrid;

    // Explicit UIA speech for all three contexts, rather than only a slider
    // accessibility valueChanged event. Announce the value once, not the full
    // Grid label, and never announce when no effective change happened.
    lb303::announceToActiveScreenReader (*active, text);
    juce::Timer::callAfterDelay (180,
        [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this)]
        {
            if (safe == nullptr) return;
            if (safe->parameterGrid.hasKeyboardFocus (true))
                safe->parameterGrid.setLineReadingMode();
            else if (safe->parameterValue.hasKeyboardFocus (true))
                safe->parameterValue.setLineReadingMode();
            else if (safe->numericEdit.hasKeyboardFocus (true))
                safe->numericEdit.setDescription (juce::String());
        });
}
void LB303AudioProcessorEditor::changeValue (int direction, int speed)
{
    const auto& p = lb303::catalog()[globalIndex()];
    // LJuno behavior: choice parameters always move by one item; continuous
    // parameters use the user-selected step width (1 / 5 / 10 / 15 / 20).
    // PageUp/PageDown apply LJuno's x40 page multiplier.
    const float multiplier = p.choiceCount > 0 ? 1.0f
                              : static_cast<float> (stepWidths[stepWidthIndex] * speed);
    setValue (processor.value (globalIndex()) + direction * p.step * multiplier);
}
void LB303AudioProcessorEditor::changeStepWidth (int direction)
{
    const int next = juce::jlimit (0, 4, stepWidthIndex + direction);
    if (next == stepWidthIndex) return; // silent limit, also for NVDA/OSARA
    stepWidthIndex = next;
    processor.editorSession.stepWidthIndex = stepWidthIndex;
    auto* active = juce::Component::getCurrentlyFocusedComponent();
    juce::Component& source = (active != nullptr && (active == this || isParentOf (active)))
        ? *active : static_cast<juce::Component&> (parameterGrid);
    lb303::announceToActiveScreenReader (source, "Step " + juce::String (stepWidths[stepWidthIndex]));
    juce::Timer::callAfterDelay (220,
        [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this)]
        {
            if (safe == nullptr) return;
            if (safe->parameterGrid.hasKeyboardFocus (true))
                safe->parameterGrid.setLineReadingMode();
            else if (safe->parameterValue.hasKeyboardFocus (true))
                safe->parameterValue.setLineReadingMode();
            else if (safe->numericEdit.hasKeyboardFocus (true))
                safe->numericEdit.setDescription (juce::String());
        });
}
void LB303AudioProcessorEditor::setBoundary (bool maximum)
{
    const auto& p = lb303::catalog()[globalIndex()];
    setValue (maximum ? p.maximum : p.minimum);
}
void LB303AudioProcessorEditor::resetParameter()
{
    setValue (lb303::catalog()[globalIndex()].initial);
}
void LB303AudioProcessorEditor::focusControl (Control target, bool defer)
{
    const auto doFocus = [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this), target]
    {
        if (safe == nullptr || safe->shortcutEditor.isVisible()) return;
        juce::Component* control = target == Control::grid
            ? static_cast<juce::Component*> (&safe->parameterGrid)
            : target == Control::value
                ? static_cast<juce::Component*> (&safe->parameterValue)
                : static_cast<juce::Component*> (&safe->numericEdit);
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        control->grabKeyboardFocus();
        // Grid/Edit emit their native accessibility focus events from
        // focusGained(). Value follows LJuno's direct accessibility focus.
        if (target == Control::value)
            if (auto* handler = control->getAccessibilityHandler()) handler->grabFocus();
    };
    if (defer) juce::MessageManager::callAsync (doFocus);
    else doFocus();
}
void LB303AudioProcessorEditor::enterEdit()
{
    editDirty = false;
    numericEdit.setText (lb303::parameterText (globalIndex(),
                                              processor.value (globalIndex())),
                         juce::dontSendNotification);
    focusControl (Control::edit);
    numericEdit.selectAll();
}
bool LB303AudioProcessorEditor::commitEdit()
{
    auto input = numericEdit.getText().trim();
    if (input.isEmpty()) return false;
    const auto& p = lb303::catalog()[globalIndex()];
    if (p.choiceCount > 0)
    {
        for (int i = 0; i < p.choiceCount; ++i)
            if (input.equalsIgnoreCase (p.choices[i]))
            {
                setValue (static_cast<float> (i));
                editDirty = false;
                return true;
            }
    }
    char* end = nullptr;
    const auto utf8 = input.toRawUTF8();
    const auto result = std::strtof (utf8, &end);
    if (end == utf8 || ! std::isfinite (result))
    {
        lb303::announceToActiveScreenReader (numericEdit, "Invalid value");
        return false;
    }
    setValue (result);
    editDirty = false;
    numericEdit.setText (lb303::parameterText (globalIndex(),
                                              processor.value (globalIndex())),
                         juce::dontSendNotification);
    return true;
}
void LB303AudioProcessorEditor::cancelEdit()
{
    editDirty = false;
    numericEdit.setText (lb303::parameterText (globalIndex(),
                                              processor.value (globalIndex())),
                         juce::dontSendNotification);
}
void LB303AudioProcessorEditor::openPresetBrowser (bool save)
{
    if (presetBrowser == nullptr || (stepEditor != nullptr && stepEditor->isOpen())) return;
    if (presetBrowser->active()) { presetBrowser->close(); return; }
    if (numericEdit.hasKeyboardFocus (true)) presetReturnControl = Control::edit;
    else if (parameterValue.hasKeyboardFocus (true)) presetReturnControl = Control::value;
    else presetReturnControl = Control::grid;
    // Store grid selection; do not steal focus from REAPER just by constructing.
    presetReturnContext = context;
    presetReturnParameter = selected;
    if (save) presetBrowser->saveAs(); else presetBrowser->browse();
}
void LB303AudioProcessorEditor::focusBackFromPreset()
{
    if (presetBrowser != nullptr && presetBrowser->active()) return;
    // Preset snapshots affect parameter values and pattern banks, not the
    // original page, selected parameter or Grid / Value / Edit target.
    if (context != presetReturnContext)
    {
        context = presetReturnContext;
        lastSelected[static_cast<size_t> (context)] = presetReturnParameter;
        populateContext();
    }
    else if (selected != presetReturnParameter)
    {
        selected = presetReturnParameter;
        parameterGrid.setSelectedId (selected + 1, juce::dontSendNotification);
        selectParameter();
    }
    refreshLabels (true);
    selectParameter();
    rememberEditorLocation();
    // Hiding the browser while its ListBox processes Enter can leave JUCE's
    // native ComboBox / UIA focus stale.  Value and Edit do not need recovery,
    // but Grid must receive a SECOND, post-event focus handoff.  Without it
    // REAPER/NVDA can appear to be on the Grid while arrow keys still go to
    // the closed list, until the user cycles Tab through Value and Edit.
    if (presetReturnControl == Control::grid)
        parameterGrid.hidePopup();
    focusControl (presetReturnControl, true);
    if (presetReturnControl == Control::grid)
    {
        const int restoreContext = context;
        const int restoreParameter = selected;
        juce::Timer::callAfterDelay (65,
            [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this),
             restoreContext, restoreParameter]
            {
                if (safe == nullptr || (safe->presetBrowser != nullptr && safe->presetBrowser->active())
                    || safe->context != restoreContext || safe->selected != restoreParameter)
                    return;
                // Never override a later deliberate Tab into Value or Edit.
                if (safe->parameterValue.hasKeyboardFocus (true)
                    || safe->numericEdit.hasKeyboardFocus (true))
                    return;
                safe->parameterGrid.hidePopup();
                safe->parameterGrid.setSelectedId (restoreParameter + 1, juce::dontSendNotification);
                safe->parameterGrid.setEntryAccessibility();
                juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
                safe->parameterGrid.grabKeyboardFocus();
                if (auto* handler = safe->parameterGrid.getAccessibilityHandler())
                    handler->grabFocus();
                // Always announce exactly the restored parameter and its
                // CURRENT value (including changes from the loaded preset).
                lb303::announceToActiveScreenReader (
                    safe->parameterGrid, safe->labelFor (restoreParameter));
                juce::Timer::callAfterDelay (250,
                    [safe, restoreContext, restoreParameter]
                    {
                        if (safe != nullptr && safe->context == restoreContext
                            && safe->selected == restoreParameter
                            && safe->parameterGrid.hasKeyboardFocus (true))
                            safe->parameterGrid.setLineReadingMode();
                    });
            });
    }
}
void LB303AudioProcessorEditor::changePreset (int direction)
{
    if (presetBrowser == nullptr || (stepEditor != nullptr && stepEditor->isOpen())) return;
    if (presetBrowser->active()) return;
    presetBrowser->previousNext (direction);
    refreshLabels (true);
    selectParameter();
}
void LB303AudioProcessorEditor::initialisePlugin()
{
    // Explicit user command only. Never steal REAPER focus at construction.
    processor.resetToInitialState();
    stepWidthIndex = 0;
    refreshLabels (true);
    selectParameter();
    juce::Component* focused = juce::Component::getCurrentlyFocusedComponent();
    auto& speaking = focused == &parameterValue ? static_cast<juce::Component&> (parameterValue)
                   : focused == &numericEdit ? static_cast<juce::Component&> (numericEdit)
                   : static_cast<juce::Component&> (parameterGrid);
    lb303::announceToActiveScreenReader (speaking, "LB-303 initialized. Both basslines, effects and 128 patterns reset");
}
void LB303AudioProcessorEditor::openStepEditor()
{
    if (stepEditor == nullptr || stepEditor->isOpen()) return;
    int lane = context < 2 ? context
        : juce::jlimit (0, 1, juce::roundToInt (processor.value (lb303::editTrackIndex)));
    juce::Component* origin = juce::Component::getCurrentlyFocusedComponent();
    if (origin == nullptr || (origin != &parameterGrid && origin != &parameterValue
                             && origin != &numericEdit)) origin = &parameterGrid;
    stepEditor->open (lane, origin);
    syncMidiShortcutMode (true);
}
// Pattern shortcuts are available from all parameter contexts, even when a
// different parameter has keyboard focus. In the Sequencer context, a B1/B2
// parameter targets its own lane; the shared Editor Track parameter (and FX)
// targets the lane chosen by Editor Track. This never changes GUI focus.
int LB303AudioProcessorEditor::shortcutPatternLane() const
{
    if (context == 0 || context == 1) return context;
    if (context == static_cast<int> (lb303::sequencerContextIndex))
    {
        const auto index = globalIndex();
        if (index == lb303::pattern1Index || index == lb303::sequencer1EnabledIndex
            || index == lb303::midiChannel1Index
            || (index >= lb303::seqPerformanceIndex (0, 0)
                && index < lb303::seqPerformanceIndex (0, lb303::sequencerPerformancePerLane)))
            return 0;
        if (index == lb303::pattern2Index || index == lb303::sequencer2EnabledIndex
            || index == lb303::midiChannel2Index
            || (index >= lb303::seqPerformanceIndex (1, 0)
                && index < lb303::seqPerformanceIndex (1, lb303::sequencerPerformancePerLane)))
            return 1;
    }
    return juce::jlimit (0, 1, juce::roundToInt (processor.value (lb303::editTrackIndex)));
}

void LB303AudioProcessorEditor::changePatternFromGrid (int direction, Control current)
{
    const int lane = shortcutPatternLane();
    const auto patternParameter = lane == 0 ? lb303::pattern1Index : lb303::pattern2Index;
    const int old = processor.currentPattern (static_cast<size_t> (lane));
    const int next = juce::jlimit (0, lb303::SequencerState::maximumSequences - 1, old + direction);
    if (next == old) return; // identical to Alt+Q: silent at first/last pattern
    if (auto* parameter = processor.parameter (patternParameter))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (next)));
        parameter->endChangeGesture();
    }
    // On TEST2.4.22+ these controls are per pattern, so update their proxy
    // values immediately rather than waiting for the editor's polling timer.
    processor.syncSelectedPatternPerformance();
    selectParameter(); // update Value/Edit when the selected parameter also changed
    auto& active = current == Control::grid ? static_cast<juce::Component&> (parameterGrid)
                 : current == Control::value ? static_cast<juce::Component&> (parameterValue)
                                             : static_cast<juce::Component&> (numericEdit);
    lb303::announceToActiveScreenReader (active,
        "Bassline " + juce::String (lane + 1) + ", Pattern " + juce::String (next + 1));
    if (current == Control::edit)
        numericEdit.selectAll();
}

// Cross-instance clipboard: full Bassline *sound page* only (no patterns, song,
// shared FX or sequencer enable/selection). Includes LFO, OSC2, channel,
// separate output and Portamento Curve, through their stable host IDs.
namespace
{
const juce::String basslineClipboardHeader = "LB303-BASSLINE-PARAMS-V1:";
constexpr int basslineClipboardMagic = 0x4c423343; // LB3C
}

void LB303AudioProcessorEditor::copyBasslineParameters (Control current)
{
    if (context >= 2) return;
    juce::MemoryOutputStream bytes;
    bytes.writeInt (basslineClipboardMagic);
    bytes.writeInt (1);
    bytes.writeInt (static_cast<int> (lb303::voiceGridParameterCount));
    for (int display = 0; display < static_cast<int> (lb303::voiceGridParameterCount); ++display)
        bytes.writeFloat (processor.value (basslineParameterIndex (context, display)));
    juce::SystemClipboard::copyTextToClipboard (basslineClipboardHeader
        + juce::Base64::toBase64 (bytes.getData(), bytes.getDataSize()));
    auto& focused = current == Control::grid ? static_cast<juce::Component&> (parameterGrid)
                 : current == Control::value ? static_cast<juce::Component&> (parameterValue)
                                             : static_cast<juce::Component&> (numericEdit);
    lb303::announceToActiveScreenReader (focused,
        "Bassline " + juce::String (context + 1) + " parameters copied");
}

void LB303AudioProcessorEditor::pasteBasslineParameters (Control current)
{
    if (context >= 2) return;
    auto& focused = current == Control::grid ? static_cast<juce::Component&> (parameterGrid)
                 : current == Control::value ? static_cast<juce::Component&> (parameterValue)
                                             : static_cast<juce::Component&> (numericEdit);
    const auto clipboard = juce::SystemClipboard::getTextFromClipboard().trim();
    if (! clipboard.startsWith (basslineClipboardHeader))
    {
        lb303::announceToActiveScreenReader (focused, "No LB-303 bassline parameters in clipboard");
        return;
    }
    juce::MemoryOutputStream decoded;
    if (! juce::Base64::convertFromBase64 (decoded, clipboard.substring (basslineClipboardHeader.length())))
    {
        lb303::announceToActiveScreenReader (focused, "Invalid bassline clipboard");
        return;
    }
    constexpr int count = static_cast<int> (lb303::voiceGridParameterCount);
    constexpr int legacyCount = count - 1;
    juce::MemoryInputStream input (decoded.getData(), decoded.getDataSize(), false);
    const auto magic = input.readInt();
    const auto version = input.readInt();
    const auto storedCount = input.readInt();
    if (magic != basslineClipboardMagic || version != 1
        || (storedCount != count && storedCount != legacyCount)
        || decoded.getDataSize() != static_cast<size_t> (12 + storedCount * 4))
    {
        lb303::announceToActiveScreenReader (focused, "Unsupported bassline clipboard");
        return;
    }
    std::array<float, lb303::voiceGridParameterCount> values {};
    for (int i = 0; i < storedCount; ++i)
    {
        const float v = input.readFloat();
        if (! std::isfinite (v))
        {
            lb303::announceToActiveScreenReader (focused, "Invalid bassline parameter");
            return;
        }
        values[static_cast<size_t> (i)] = v;
    }
    // New AHDSR page inserts Hold immediately after Attack (visible slot 12).
    // A legacy clipboard omits this row; preserve its destination's Hold.
    constexpr int holdDisplayIndex = 12;
    // Never paste to the sequencer or FX contexts. Do not touch pattern banks.
    for (int display = 0; display < storedCount; ++display)
    {
        const int targetDisplay = storedCount == legacyCount && display >= holdDisplayIndex
            ? display + 1 : display;
        if (auto* param = processor.parameter (basslineParameterIndex (context, targetDisplay)))
        {
            const auto& info = lb303::catalog()[basslineParameterIndex (context, targetDisplay)];
            const auto bounded = juce::jlimit (info.minimum, info.maximum, values[static_cast<size_t> (display)]);
            const auto value = param->convertTo0to1 (bounded);
            param->beginChangeGesture();
            param->setValueNotifyingHost (value);
            param->endChangeGesture();
        }
    }
    refreshLabels (true);
    selectParameter();
    lb303::announceToActiveScreenReader (focused,
        "Parameters pasted to Bassline " + juce::String (context + 1));
}

bool LB303AudioProcessorEditor::mainShortcutContext() const
{
    return ! shortcutEditor.isVisible() && ! aboutOpen && ! helpLanguageMenuOpen
        && (stepEditor == nullptr || ! stepEditor->isOpen())
        && (presetBrowser == nullptr || ! presetBrowser->active());
}
namespace
{
juce::File keyboardThemeFile()
{
    return lb303::shortcuts::Settings::file().getSiblingFile ("keyboard-themes.xml");
}
constexpr const char* themeSections[] { "Bassline1", "Bassline2", "Sequencer", "FX" };
}
void LB303AudioProcessorEditor::loadKeyboardThemes()
{
    if (auto xml = juce::XmlDocument::parse (keyboardThemeFile()); xml != nullptr && xml->hasTagName ("KEYBOARD_THEMES"))
        for (size_t i = 0; i < keyboardThemes.size(); ++i)
            keyboardThemes[i] = xml->getBoolAttribute (themeSections[i], false);
}
bool LB303AudioProcessorEditor::saveKeyboardThemes()
{
    const auto file = keyboardThemeFile();
    if (file.getParentDirectory().createDirectory().failed()) return false;
    juce::XmlElement xml ("KEYBOARD_THEMES");
    for (size_t i = 0; i < keyboardThemes.size(); ++i) xml.setAttribute (themeSections[i], keyboardThemes[i]);
    return file.replaceWithText (xml.toString());
}
void LB303AudioProcessorEditor::updateShortcutHints()
{
    editShortcutsButton.setDescription (shortcutSettings.hint ("editShortcuts"));
    help.setDescription (shortcutSettings.hint ("help"));
    aboutButton.setDescription (shortcutSettings.hint ("about"));
    previousPreset.setDescription (shortcutSettings.hint ("previousPreset"));
    nextPreset.setDescription (shortcutSettings.hint ("nextPreset"));
    browserButton.setDescription (shortcutSettings.hint ("browser"));
    saveButton.setDescription (shortcutSettings.hint ("save"));
    parameterGrid.setLineReadingMode();
    numericEdit.setDescription (shortcutSettings.hint ("numeric"));
    repaint();
}
void LB303AudioProcessorEditor::focusShortcutButton()
{
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
    editShortcutsButton.grabKeyboardFocus();
    if (auto* handler = editShortcutsButton.getAccessibilityHandler()) handler->grabFocus();
}
void LB303AudioProcessorEditor::openShortcutEditor()
{
    if (! mainShortcutContext()) return;
    if (numericEdit.hasKeyboardFocus (true) && editDirty && ! commitEdit()) return;
    shortcutSettings = lb303::shortcuts::Settings::load();
    shortcutSettings.publishMidi (processor.midiCommandRouter);
    updateShortcutHints();
    for (auto* c : std::array<juce::Component*, 10> { &parameterGrid, &parameterValue, &numericEdit, &editShortcutsButton,
        &previousPreset, &nextPreset, &browserButton, &saveButton, &help, &aboutButton }) c->setEnabled (false);
    shortcutEditor.open (shortcutSettings);
    syncMidiShortcutMode (true);
}
void LB303AudioProcessorEditor::closeShortcutEditor()
{
    shortcutEditor.setVisible (false);
    syncMidiShortcutMode (true);
    for (auto* c : std::array<juce::Component*, 10> { &parameterGrid, &parameterValue, &numericEdit, &editShortcutsButton,
        &previousPreset, &nextPreset, &browserButton, &saveButton, &help, &aboutButton }) c->setEnabled (true);
    focusShortcutButton();
}
bool LB303AudioProcessorEditor::handleKey (const juce::KeyPress& key, Control current)
{
    if (! mainShortcutContext()) return false;
    using namespace lb303::shortcuts;
    const auto chord = fromKey (key);
    // Native clipboard and editing commands keep priority in a text field.
    if (current == Control::edit && (chord.mods == ctrl || chord.mods == command)
        && juce::String ("ACVXYZ").containsChar (static_cast<juce::juce_wchar> (chord.code))) return false;
    if (const auto row = shortcutSettings.assigned (chord); row >= 0)
        return executeShortcut (row, current);
    if (shortcutSettings.original (chord) >= 0) return true;
    // Main shortcuts are exact chords. Prevent old permissive Alt handlers
    // from bypassing a disabled/reassigned command through modifier aliases.
    if (key.getModifiers().isAltDown()) return true;
    if (key.getModifiers().isCtrlDown() && current != Control::edit
        && (chord.code == juce::KeyPress::homeKey || chord.code == juce::KeyPress::endKey)) return true;
    return dispatchKey (key, current);
}
bool LB303AudioProcessorEditor::dispatchKey (const juce::KeyPress& key, Control current)
{
    // Arrow/shortcut/navigation keys end the preceding incremental prefix.
    // Normal typing in Edit remains native, not type-ahead.
    if (lb303ParameterSearchCharacter (key) == 0 || current == Control::edit)
        parameterSearch.reset();
    const auto code = key.getKeyCode();
    const auto mods = key.getModifiers();
    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    const auto letter = [code, ch] (juce::juce_wchar c)
    {
        return ch == c || code == juce::CharacterFunctions::toUpperCase (c);
    };
    // Alt+C/Alt+V operate ONLY on the two Bassline sound pages. On
    // Sequencer and FX they intentionally make no change. Alt+V replaces the
    // former direct Value-focus shortcut (Tab still navigates Value).
    if (mods.isAltDown() && ! mods.isCtrlDown() && ! mods.isShiftDown()
        && ! mods.isCommandDown() && (letter ('c') || letter ('v')))
    {
        if (context < 2)
        {
            if (current == Control::edit && editDirty && ! commitEdit()) return true;
            if (letter ('c')) copyBasslineParameters (current);
            else pasteBasslineParameters (current);
        }
        return true;
    }
    // Space target is shared by all four parameter pages and the Alt+Q editor.
    // It is instance-only and does not change the selected parameter or focus.
    if (mods.isAltDown() && ! mods.isCtrlDown() && ! mods.isCommandDown() && letter ('p'))
    {
        const bool toPreview = processor.toggleSpaceTarget();
        auto* active = current == Control::grid ? static_cast<juce::Component*> (&parameterGrid)
                     : current == Control::value ? static_cast<juce::Component*> (&parameterValue)
                                                  : static_cast<juce::Component*> (&numericEdit);
        lb303::announceToActiveScreenReader (*active,
            toPreview ? "Space: Sequencer preview" : "Space: DAW");
        return true;
    }
    if (code == juce::KeyPress::spaceKey && ! mods.isAltDown()
        && ! mods.isCtrlDown() && ! mods.isCommandDown() && ! mods.isShiftDown())
    {
        if (! processor.spaceControlsSequencerPreview()) return false;
        const bool running = processor.toggleSequencerPreview();
        auto* active = current == Control::grid ? static_cast<juce::Component*> (&parameterGrid)
                     : current == Control::value ? static_cast<juce::Component*> (&parameterValue)
                                                  : static_cast<juce::Component*> (&numericEdit);
        juce::ignoreUnused (running, active);
        return true;
    }
    // TEST2.4.24: share the same Song/Pattern state as Alt+Q, but keep Alt+P
    // completely independent. In DAW mode Space remains REAPER's key. In
    // Preview mode Space plays whichever of Song/Pattern Alt+M selected here.
    if (mods.isAltDown() && ! mods.isCtrlDown() && ! mods.isCommandDown()
        && ! mods.isShiftDown() && letter ('m'))
    {
        const bool song = ! processor.songs.songMode();
        processor.endSongAudition();
        processor.songs.setSongMode (song);
        processor.restartSongPreviewClock();
        auto& active = current == Control::grid ? static_cast<juce::Component&> (parameterGrid)
                     : current == Control::value ? static_cast<juce::Component&> (parameterValue)
                                                 : static_cast<juce::Component&> (numericEdit);
        lb303::announceToActiveScreenReader (active,
            song ? "Sequencer preview: Song" : "Sequencer preview: Pattern");
        return true;
    }
    // Windows JUCE maps commandModifier to ctrlModifier. Requiring Ctrl
    // while forbidding Command makes this shortcut IMPOSSIBLE on Windows.
    // Handle the actual Ctrl+Up/Down chord before the native ComboBox/Slider.
    if (mods.isCtrlDown() && ! mods.isAltDown() && ! mods.isShiftDown()
        && (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey))
    {
        // If an Edit value is being typed, commit it before switching patterns
        // so the new pattern's stored value is not overwritten by stale text.
        if (current == Control::edit && editDirty && ! commitEdit()) return true;
        changePatternFromGrid (code == juce::KeyPress::upKey ? 1 : -1, current);
        return true;
    }
    // LJuno preset shortcuts work from Grid, Value and Edit, while preserving
    // the current parameter, context and the native parameter Tab cycle.
    if (mods.isAltDown() && ! mods.isCtrlDown() && ! mods.isCommandDown())
    {
        if (letter ('h')) { showHelpLanguageMenu(); return true; }
        if (letter ('a')) { openAbout(); return true; }
        if (letter ('b')) { openPresetBrowser (false); return true; }
        if (letter ('s')) { openPresetBrowser (true); return true; }
        if (letter ('i')) { initialisePlugin(); return true; }
        if (letter ('+') || code == juce::KeyPress::numberPadAdd
            || (code == '=' && mods.isShiftDown()))
        { changePreset (1); return true; }
        if (letter ('-') || code == '-' || code == juce::KeyPress::numberPadSubtract)
        { changePreset (-1); return true; }
    }
    // Match LR-608 TEST36.3: on Windows Command and Ctrl are the SAME bit.
    // Do not reject Ctrl by also requiring !mods.isCommandDown().
    if (mods.isCtrlDown() && mods.isShiftDown() && !mods.isAltDown() && letter ('a'))
    {
        auto& focused = current == Control::grid ? static_cast<juce::Component&>(parameterGrid)
            : current == Control::value ? static_cast<juce::Component&>(parameterValue)
                                        : static_cast<juce::Component&>(numericEdit);
        auto* param = selectedAutomationParameter();
        if (param == nullptr)
        {
            lb303::announceToActiveScreenReader(focused, "No automatable parameter selected");
            return true;
        }
        if (toggleHostAutomationEnvelope(param, focused)) return true;
        lb303::announceToActiveScreenReader(focused, "Direct automation toggle unavailable. Last touched: " + param->getName(160));
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->getValue());
        param->endChangeGesture();
        return true;
    }
    if (mods.isCtrlDown() && !mods.isAltDown() && code == juce::KeyPress::tabKey)
    {
        if (current == Control::edit && editDirty && ! commitEdit()) return true;
        changeContext(mods.isShiftDown() ? -1 : 1);
        return true;
    }
    if (mods.isAltDown() && letter ('q')) { openStepEditor(); return true; }
    if (mods.isAltDown())
    {
        if (letter ('l')) { focusControl (Control::grid, current == Control::edit); return true; }
        if (letter ('e')) { enterEdit(); return true; }
        if (letter ('q')) { openStepEditor(); return true; }
        if (current == Control::grid && keyboardTheme() && ! mods.isShiftDown()
            && (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey))
        {
            const int target = lb303::parameterKeyboard::blockTarget (selected, code == juce::KeyPress::downKey ? 1 : -1, currentParameterCount());
            if (target >= 0) changeSelection (target);
            return true;
        }
        if (code == juce::KeyPress::upKey) { changeValue (1, mods.isShiftDown() ? 10 : 1); return true; }
        if (code == juce::KeyPress::downKey) { changeValue (-1, mods.isShiftDown() ? 10 : 1); return true; }
        if (code == juce::KeyPress::leftKey) { changeStepWidth (-1); return true; }
        if (code == juce::KeyPress::rightKey) { changeStepWidth (1); return true; }
        // Mirror LJuno's Alt shortcuts: Home = maximum, End = minimum.
        if (code == juce::KeyPress::homeKey) { setBoundary (true); return true; }
        if (code == juce::KeyPress::endKey) { setBoundary (false); return true; }
        if (code == juce::KeyPress::pageUpKey) { changeValue (1, valuePageStep); return true; }
        if (code == juce::KeyPress::pageDownKey) { changeValue (-1, valuePageStep); return true; }
        return current == Control::edit; // no Alt text inserted in the numeric editor
    }
    if (current == Control::edit)
    {
        if (code == juce::KeyPress::escapeKey)
        {
            cancelEdit();
            focusControl (Control::grid, true);
            return true;
        }
        if (code == juce::KeyPress::tabKey || code == juce::KeyPress::returnKey)
        {
            if (! commitEdit()) return true;
            if (code == juce::KeyPress::tabKey && ! mods.isShiftDown()) focusShortcutButton();
            else focusControl (code == juce::KeyPress::tabKey ? Control::value : Control::grid, true);
            return true;
        }
        return false; // native text editing, arrow movement, clipboard, etc.
    }
    if (code == juce::KeyPress::tabKey && ! mods.isCtrlDown() && ! mods.isCommandDown())
    {
        if (current == Control::grid)
        {
            if (mods.isShiftDown()) focusShortcutButton();
            else focusControl (Control::value);
        }
        else if (mods.isShiftDown()) focusControl (Control::grid);
        else enterEdit();
        return true;
    }
    if (code == juce::KeyPress::returnKey)
    {
        focusControl (current == Control::grid ? Control::value : Control::grid);
        return true;
    }
    if (code == juce::KeyPress::backspaceKey) { resetParameter(); return true; }
    if (current == Control::grid && keyboardTheme() && ! mods.isAnyModifierKeyDown())
    {
        const int offset = lb303::shortcuts::isFunctionKey (code) ? -1 : lb303::parameterKeyboard::keyOffset (code);
        if (offset >= 0)
        {
            const int target = lb303::parameterKeyboard::keyTarget (selected, offset, currentParameterCount());
            if (target == selected) lb303::announceToActiveScreenReader (parameterGrid, labelFor (selected));
            else if (target >= 0) changeSelection (target);
            return true;
        }
        if (code == juce::KeyPress::upKey) { changeValue (1); return true; }
        if (code == juce::KeyPress::downKey) { changeValue (-1); return true; }
        if (code == juce::KeyPress::leftKey) { changeStepWidth (-1); return true; }
        if (code == juce::KeyPress::rightKey) { changeStepWidth (1); return true; }
        if (code == juce::KeyPress::pageUpKey) { changeValue (1, valuePageStep); return true; }
        if (code == juce::KeyPress::pageDownKey) { changeValue (-1, valuePageStep); return true; }
        if (code == juce::KeyPress::homeKey) { setBoundary (true); return true; }
        if (code == juce::KeyPress::endKey) { setBoundary (false); return true; }
    }
    // TEST2.4.67: use the same incremental type-ahead as LSampler TEST165
    // and LJuno TEST120, including word starts and Shift+digits backwards.
    // Name-only: never match the parameter VALUE displayed in the Grid line.
    if (current == Control::grid || current == Control::value)
    {
        if (const auto character = lb303ParameterSearchCharacter (key); character != 0)
        {
            const int count = currentParameterCount();
            const int found = parameterSearch.next (
                static_cast<wchar_t> (character), selected, count,
                mods.isShiftDown() ? -1 : 1, juce::Time::getMillisecondCounter(),
                [this] (int index)
                {
                    return std::wstring (lb303::catalog()[globalIndex (index)].name
                                             .trimStart().toWideCharPointer());
                });
            if (found >= 0 && found != selected)
            {
                changeSelection (found);
                if (current == Control::value)
                {
                    // Keep Value focused, with the selected item spoken by NVDA.
                    parameterValue.setLineReadingMode();
                    lb303::announceToActiveScreenReader (parameterValue, labelFor (found));
                }
            }
            return true; // suppress native one-letter ComboBox fallback
        }
    }
    if (current == Control::value)
    {
        if (code == juce::KeyPress::upKey) { changeValue (1); return true; }
        if (code == juce::KeyPress::downKey) { changeValue (-1); return true; }
        if (code == juce::KeyPress::leftKey) { changeStepWidth (-1); return true; }
        if (code == juce::KeyPress::rightKey) { changeStepWidth (1); return true; }
        if (code == juce::KeyPress::pageUpKey) { changeValue (1, valuePageStep); return true; }
        if (code == juce::KeyPress::pageDownKey) { changeValue (-1, valuePageStep); return true; }
        // Match LJuno: Home=max, End=min, both on Value and with Alt.
        if (code == juce::KeyPress::homeKey) { setBoundary (true); return true; }
        if (code == juce::KeyPress::endKey) { setBoundary (false); return true; }
        return false;
    }
    parameterGrid.setLineReadingMode();
    if (mods.isCtrlDown() && code == juce::KeyPress::homeKey) { changeSelection (0); return true; }
    if (mods.isCtrlDown() && code == juce::KeyPress::endKey)
    { changeSelection (currentParameterCount() - 1); return true; }
    if (! mods.isCtrlDown() && ! mods.isCommandDown())
    {
        if (context == static_cast<int> (lb303::fxContextIndex))
        {
            const auto cell = fxCell (selected);
            const int count = fxColumnLengths[static_cast<size_t> (cell.first)];
            if (code == juce::KeyPress::homeKey)
            { const int pos = fxCellIndex (cell.first, 0); if (pos >= 0) changeSelection (pos); return true; }
            if (code == juce::KeyPress::endKey)
            { const int pos = fxCellIndex (cell.first, count - 1); if (pos >= 0) changeSelection (pos); return true; }
            if (code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey)
            {
                const int offset = code == juce::KeyPress::pageUpKey ? -5 : 5;
                const int pos = fxCellIndex (cell.first, juce::jlimit (0, count - 1, cell.second + offset));
                if (pos >= 0) changeSelection (pos);
                return true;
            }
        }
        if (code == juce::KeyPress::upKey) { moveInGrid (-1, 0); return true; }
        if (code == juce::KeyPress::downKey) { moveInGrid (1, 0); return true; }
        if (code == juce::KeyPress::leftKey) { moveInGrid (0, -1); return true; }
        if (code == juce::KeyPress::rightKey) { moveInGrid (0, 1); return true; }
        if (code == juce::KeyPress::homeKey)
        { changeSelection ((selected / rowsPerColumn) * rowsPerColumn); return true; }
        if (code == juce::KeyPress::endKey)
        { changeSelection (juce::jmin (currentParameterCount() - 1,
                                     (selected / rowsPerColumn + 1) * rowsPerColumn - 1)); return true; }
        if (code == juce::KeyPress::pageUpKey)
        {
            changeSelection (juce::jmax ((selected / rowsPerColumn) * rowsPerColumn,
                                        selected - 5));
            return true;
        }
        if (code == juce::KeyPress::pageDownKey)
        {
            changeSelection (juce::jmin (juce::jmin (
                                    currentParameterCount() - 1,
                                    (selected / rowsPerColumn + 1) * rowsPerColumn - 1),
                                    selected + 5));
            return true;
        }
    }
    return false;
}

// Help and About use the same workflow as LJuno-116. The help is a bundled
// HTML document opened by the OS; it is never downloaded at run time.
void LB303AudioProcessorEditor::showHelpLanguageMenu()
{
    if (helpLanguageMenuOpen || aboutOpen
        || (presetBrowser != nullptr && presetBrowser->active())
        || (stepEditor != nullptr && stepEditor->isOpen()))
        return;

    // The Help button is deliberately outside Grid/Value/Edit's Tab cycle.
    // An Esc from a native popup therefore cannot rely on the button to
    // restore keyboard and Windows UI Automation focus to the original field.
    helpLanguageMenuOpen = true;
    ++helpFocusRestoreGeneration; // cancel any return from an earlier popup
    juce::PopupMenu menu;
    menu.setLookAndFeel (helpMenuLookAndFeel.get());
    menu.addSectionHeader ("Help language");
    menu.addItem (1, "English");
    menu.addItem (2, "Italiano");
    menu.addItem (3, juce::String::fromUTF8 ("Español"));
    menu.addItem (4, juce::String::fromUTF8 ("Français"));
    menu.addItem (5, juce::String::fromUTF8 ("Русский"));
    menu.addItem (6, juce::String::fromUTF8 ("中文"));
    menu.addItem (7, juce::String::fromUTF8 ("日本語"));
    const auto original = numericEdit.hasKeyboardFocus (true) ? Control::edit
                        : parameterValue.hasKeyboardFocus (true) ? Control::value
                        : Control::grid;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&help),
        [safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this), original] (int result)
        {
            if (safe == nullptr) return;
            safe->helpLanguageMenuOpen = false;
            if (result == 0)
            {
                // Esc must return to the same *working* Grid, Value or Edit,
                // including the native UIA focus event used by NVDA.
                safe->restoreFocusAfterHelpMenu (original);
                return;
            }
            static constexpr const char* codes[] { "en", "it", "es", "fr", "ru", "zh", "ja" };
            if (juce::isPositiveAndBelow (result - 1, 7))
                safe->openHelp (codes[result - 1]);
        });
}

// A JUCE PopupMenu briefly owns both the native Windows keyboard focus and
// the accessibility focus. A single grabKeyboardFocus() during its close can
// leave the Grid ComboBox and numeric Edit logically focused, but unable to
// receive arrow keys until the user cycles Tab. Restore both focus layers
// *after* the native popup has gone, as for the preset browser.
void LB303AudioProcessorEditor::restoreFocusAfterHelpMenu (Control original)
{
    const auto expectedContext = context;
    const auto expectedParameter = selected;
    const auto generation = ++helpFocusRestoreGeneration;
    const auto safe = juce::Component::SafePointer<LB303AudioProcessorEditor> (this);

    const auto restore = [safe, original, expectedContext, expectedParameter, generation]
    {
        if (safe == nullptr || safe->helpFocusRestoreGeneration != generation
            || safe->helpLanguageMenuOpen || safe->aboutOpen || ! safe->isShowing()
            || (safe->presetBrowser != nullptr && safe->presetBrowser->active())
            || (safe->stepEditor != nullptr && safe->stepEditor->isOpen())
            || safe->context != expectedContext || safe->selected != expectedParameter)
            return;

        // Do not take focus back from a deliberate Tab or shortcut into one
        // of the *other* two editing controls while the timer was waiting.
        if ((original != Control::grid && safe->parameterGrid.hasKeyboardFocus (true))
            || (original != Control::value && safe->parameterValue.hasKeyboardFocus (true))
            || (original != Control::edit && safe->numericEdit.hasKeyboardFocus (true)))
            return;

        juce::Component* target = nullptr;
        if (original == Control::grid)
        {
            safe->parameterGrid.hidePopup();
            safe->parameterGrid.setSelectedId (expectedParameter + 1,
                                                juce::dontSendNotification);
            safe->parameterGrid.setEntryAccessibility();
            target = &safe->parameterGrid;
        }
        else if (original == Control::value)
        {
            safe->parameterValue.setEntryAccessibility();
            target = &safe->parameterValue;
        }
        else
        {
            safe->numericEdit.setTitle (
                "Edit. " + juce::String (lb303::catalog()[safe->globalIndex()].name));
            safe->numericEdit.setDescription (safe->shortcutSettings.hint ("numeric"));
            target = &safe->numericEdit;
        }

        // Unlike the old focusControl() call, this ALWAYS refreshes UIA focus
        // (also for Grid and Edit) even if JUCE thinks the same child still
        // owns keyboard focus after the modal popup closed.
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        target->grabKeyboardFocus();
        if (auto* handler = target->getAccessibilityHandler())
            handler->grabFocus();
    };

    // Both handoffs take place outside PopupMenu's Escape/callback stack.
    // A second handoff covers the native close notification arriving after
    // the first one, without overriding later navigation or another overlay.
    juce::Timer::callAfterDelay (75, restore);
    juce::Timer::callAfterDelay (210, restore);

    juce::Timer::callAfterDelay (450,
        [safe, original, expectedContext, expectedParameter, generation]
        {
            if (safe == nullptr || safe->helpFocusRestoreGeneration != generation
                || safe->context != expectedContext || safe->selected != expectedParameter)
                return;
            if (original == Control::grid && safe->parameterGrid.hasKeyboardFocus (true))
                safe->parameterGrid.setLineReadingMode();
            else if (original == Control::value && safe->parameterValue.hasKeyboardFocus (true))
                safe->parameterValue.setLineReadingMode();
            else if (original == Control::edit && safe->numericEdit.hasKeyboardFocus (true))
                safe->numericEdit.setDescription (juce::String());
        });
}

void LB303AudioProcessorEditor::openHelp (const juce::String& languageCode)
{
    int dataSize = 0;
    const auto* data = BinaryData::getNamedResource ("LB303Help_html", dataSize);
    if (data == nullptr || dataSize <= 0)
    {
        lb303::announceToActiveScreenReader (parameterGrid, "Help file unavailable");
        return;
    }
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getChildFile ("LB-303 Help");
    if (folder.createDirectory().failed())
    {
        lb303::announceToActiveScreenReader (parameterGrid, "Cannot create help folder");
        return;
    }
    auto html = juce::String::fromUTF8 (data, dataSize);
    const auto safeLanguage = juce::StringArray { "en", "it", "es", "fr", "ru", "zh", "ja" }
        .contains (languageCode) ? languageCode : "en";
    // Identical language-selection logic to LJuno: selected page is opened
    // immediately, yet links in the HTML let users switch languages.
    html = html.replace ("const supported=",
                         "const requestedLanguage='" + safeLanguage + "';const supported=");
    html = html.replace (":'en';document.querySelectorAll",
                         ":requestedLanguage;document.querySelectorAll");
    const auto file = folder.getChildFile ("LB-303 Help " + safeLanguage + ".html");
    if (! file.replaceWithText (html, false, false, "\n"))
    {
        lb303::announceToActiveScreenReader (parameterGrid, "Cannot write help file");
        return;
    }
    // Let Windows open the real HTML file in the default browser, as LJuno.
    if (! file.startAsProcess())
        lb303::announceToActiveScreenReader (parameterGrid, "Cannot open help in the default browser");
}

void LB303AudioProcessorEditor::openAbout()
{
    if (aboutOpen || (stepEditor != nullptr && stepEditor->isOpen())
        || (presetBrowser != nullptr && presetBrowser->active()))
        return;
    aboutReturnControl = numericEdit.hasKeyboardFocus (true) ? Control::edit
                         : parameterValue.hasKeyboardFocus (true) ? Control::value
                         : Control::grid;
    aboutOpen = true;
    for (auto* control : { static_cast<juce::Component*> (&parameterGrid),
                           static_cast<juce::Component*> (&parameterValue),
                           static_cast<juce::Component*> (&numericEdit),
                           static_cast<juce::Component*> (&previousPreset),
                           static_cast<juce::Component*> (&nextPreset),
                           static_cast<juce::Component*> (&browserButton),
                           static_cast<juce::Component*> (&saveButton),
                           static_cast<juce::Component*> (&help),
                           static_cast<juce::Component*> (&aboutButton),
                           static_cast<juce::Component*> (&editShortcutsButton) })
        control->setEnabled (false);
    for (auto* control : { static_cast<juce::Component*> (&aboutInfo),
                           static_cast<juce::Component*> (&aboutProject),
                           static_cast<juce::Component*> (&aboutContact),
                           static_cast<juce::Component*> (&aboutClose) })
    {
        control->setVisible (true);
        control->toFront (false);
    }
    aboutInfo.setCaretPosition (0);
    repaint();
    juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
    aboutInfo.grabKeyboardFocus();
    if (auto* handler = aboutInfo.getAccessibilityHandler()) handler->grabFocus();
}

void LB303AudioProcessorEditor::closeAbout()
{
    if (! aboutOpen) return;
    aboutOpen = false;
    for (auto* control : { static_cast<juce::Component*> (&aboutInfo),
                           static_cast<juce::Component*> (&aboutProject),
                           static_cast<juce::Component*> (&aboutContact),
                           static_cast<juce::Component*> (&aboutClose) })
        control->setVisible (false);
    for (auto* control : { static_cast<juce::Component*> (&parameterGrid),
                           static_cast<juce::Component*> (&parameterValue),
                           static_cast<juce::Component*> (&numericEdit),
                           static_cast<juce::Component*> (&previousPreset),
                           static_cast<juce::Component*> (&nextPreset),
                           static_cast<juce::Component*> (&browserButton),
                           static_cast<juce::Component*> (&saveButton),
                           static_cast<juce::Component*> (&help),
                           static_cast<juce::Component*> (&aboutButton),
                           static_cast<juce::Component*> (&editShortcutsButton) })
        control->setEnabled (true);
    repaint();
    focusControl (aboutReturnControl, true);
}

void LB303AudioProcessorEditor::openProjectPage()
{
    if (! juce::URL (lb303ProjectUrl).launchInDefaultBrowser())
        lb303::announceToActiveScreenReader (aboutProject, "Cannot open LB-303 GitHub project page");
}

void LB303AudioProcessorEditor::openContactEmail()
{
    if (! juce::URL (juce::String ("mailto:") + lb303ContactEmail).launchInDefaultBrowser())
        lb303::announceToActiveScreenReader (aboutContact, "Cannot open the email application");
}

bool LB303AudioProcessorEditor::navigateAboutText (const juce::KeyPress& key)
{
    const auto code = key.getKeyCode();
    const bool select = key.getModifiers().isShiftDown();
    const bool word = key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown();
    // TextEditor emits native accessibility/caret events. Avoid duplicate speech.
    if (code == juce::KeyPress::leftKey)  { aboutInfo.moveCaretLeft (word, select); return true; }
    if (code == juce::KeyPress::rightKey) { aboutInfo.moveCaretRight (word, select); return true; }
    if (code == juce::KeyPress::upKey)
    {
        if (word && select) aboutInfo.moveCaretToTop (true);
        else aboutInfo.moveCaretUp (select);
        return true;
    }
    if (code == juce::KeyPress::downKey)
    {
        if (word && select) aboutInfo.moveCaretToEnd (true);
        else aboutInfo.moveCaretDown (select);
        return true;
    }
    if (code == juce::KeyPress::homeKey)
    {
        if (word) aboutInfo.moveCaretToTop (select);
        else aboutInfo.moveCaretToStartOfLine (select);
        return true;
    }
    if (code == juce::KeyPress::endKey)
    {
        if (word) aboutInfo.moveCaretToEnd (select);
        else aboutInfo.moveCaretToEndOfLine (select);
        return true;
    }
    if (code == juce::KeyPress::pageUpKey) { aboutInfo.pageUp (select); return true; }
    if (code == juce::KeyPress::pageDownKey) { aboutInfo.pageDown (select); return true; }
    const auto ch = juce::CharacterFunctions::toLowerCase (static_cast<juce::juce_wchar> (code));
    if (word && ch == 'a') { aboutInfo.selectAll(); return true; }
    if (word && ch == 'c') { aboutInfo.copyToClipboard(); return true; }
    return false;
}

// KeyListener receives About button events, including Esc/Tab from the links.
bool LB303AudioProcessorEditor::keyPressed (const juce::KeyPress& key, juce::Component* source)
{
    if (aboutOpen) return handleAboutKey (key, source);
    if (source != &editShortcutsButton || ! mainShortcutContext()) return false;
    const auto chord = lb303::shortcuts::fromKey (key);
    if (chord.code == juce::KeyPress::tabKey && (chord.mods == 0 || chord.mods == lb303::shortcuts::shift))
    {
        if (chord.mods == 0) focusControl (Control::grid);
        else enterEdit();
        return true;
    }
    if (chord.mods == 0 && (chord.code == juce::KeyPress::returnKey || chord.code == juce::KeyPress::spaceKey))
    { openShortcutEditor(); return true; }
    if (shortcutSettings.assigned (chord) >= 0 || shortcutSettings.original (chord) >= 0)
        return handleKey (key, Control::grid);
    return false;
}

bool LB303AudioProcessorEditor::handleAboutKey (const juce::KeyPress& key, juce::Component* source)
{
    if (! aboutOpen) return false;
    const int code = key.getKeyCode();
    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (code == juce::KeyPress::escapeKey || (key.getModifiers().isAltDown() && ch == 'c'))
    {
        closeAbout();
        return true;
    }
    if (code == juce::KeyPress::tabKey)
    {
        const bool forward = ! key.getModifiers().isShiftDown();
        juce::Component* target = nullptr;
        if (forward)
        {
            if (source == &aboutInfo) target = &aboutProject;
            else if (source == &aboutProject) target = &aboutContact;
            else if (source == &aboutContact) target = &aboutClose;
            else target = &aboutInfo;
        }
        else
        {
            if (source == &aboutInfo) target = &aboutClose;
            else if (source == &aboutClose) target = &aboutContact;
            else if (source == &aboutContact) target = &aboutProject;
            else target = &aboutInfo;
        }
        target->grabKeyboardFocus();
        if (auto* handler = target->getAccessibilityHandler()) handler->grabFocus();
        return true;
    }
    if (source == &aboutInfo && navigateAboutText (key)) return true;
    if (code == juce::KeyPress::returnKey)
    {
        if (source == &aboutProject) openProjectPage();
        else if (source == &aboutContact) openContactEmail();
        else closeAbout();
        return true;
    }
    // About is modal; keys must not modify underlying synth parameters.
    return true;
}

bool LB303AudioProcessorEditor::executeShortcut (int row, Control current)
{
    using namespace lb303::shortcuts;
    const auto& definition = definitions[static_cast<size_t> (row)];
    const auto original = definition.original;
    if (juce::String (definition.id) == "editShortcuts") { openShortcutEditor(); return true; }
    if (definition.section != nullptr)
    {
        if (current == Control::edit && editDirty && !commitEdit()) return true;
        const int target = juce::String (definition.section) == "Bassline 1" ? 0
            : juce::String (definition.section) == "Bassline 2" ? 1
            : juce::String (definition.section) == "Sequencer" ? 2 : 3;
        if (target != context)
        {
            lastSelected[static_cast<size_t> (context)] = selected;
            context = target; loadKeyboardThemes(); populateContext(); rememberEditorLocation();
        }
        focusControl (Control::grid, true);
        lb303::announceToActiveScreenReader (parameterGrid, contextName() + (keyboardTheme() ? ", Keyboard" : ""));
        return true;
    }
    if (original == definitions[0].original)
    {
        if (! themeKeyDown)
        {
            themeKeyDown = true;
            if (current == Control::edit && editDirty && ! commitEdit()) return true;
            loadKeyboardThemes();
            const bool enabled = ! keyboardTheme();
            keyboardThemes[static_cast<size_t> (context)] = enabled;
            if (! saveKeyboardThemes())
            {
                keyboardThemes[static_cast<size_t> (context)] = ! enabled;
                lb303::announceToActiveScreenReader (parameterGrid, "Could not save keyboard theme");
                return true;
            }
            parameterSearch.reset();
            repaint();
            lb303::announceToActiveScreenReader (parameterGrid, enabled ? "Keyboard" : "Standard");
        }
        return true;
    }
    dispatchKey (toKey (original), current);
    return true;
}
void LB303AudioProcessorEditor::visibilityChanged() { syncMidiShortcutMode (true); }
unsigned LB303AudioProcessorEditor::midiShortcutScope() const
{
    using namespace lb303::shortcuts;
    if (!isShowing()) return 0;
    if (shortcutEditor.isVisible()) return shortcutEditor.isMidiLearning() ? lb303::midiCommands::learn : 0;
    if (juce::Component::getCurrentlyModalComponent() != nullptr) return 0;
    if (stepEditor != nullptr && stepEditor->isOpen()) return stepEditor->shortcutScope();
    return mainShortcutContext() ? general : 0;
}
void LB303AudioProcessorEditor::syncMidiShortcutMode (bool force)
{
    const auto scope = midiShortcutScope();
    processor.midiCommandRouter.setMode (scope, force);
    if (isShowing() && (shortcutSettings.hasMidiBindings() || scope == lb303::midiCommands::learn))
    {
        if (!midiShortcutTimer.isTimerRunning()) midiShortcutTimer.startTimer (20);
    }
    else midiShortcutTimer.stopTimer();
}
void LB303AudioProcessorEditor::drainMidiShortcuts()
{
    using namespace lb303::shortcuts;
    auto& router = processor.midiCommandRouter;
    syncMidiShortcutMode();
    lb303::midiCommands::Action action;
    for (int count = 0; count < 32 && router.pop (action); ++count)
    {
        if (action.token != router.token()) continue;
        if (action.row < 0) shortcutEditor.acceptMidi (action.event);
        else if (juce::isPositiveAndBelow (action.row, static_cast<int> (definitions.size())))
        {
            const auto scope = midiShortcutScope();
            const auto& d = definitions[static_cast<size_t> (action.row)];
            if ((scope & d.scopes) != 0)
            {
                if (scope == general)
                {
                    const auto control = numericEdit.hasKeyboardFocus (true) ? Control::edit
                        : parameterValue.hasKeyboardFocus (true) ? Control::value : Control::grid;
                    themeKeyDown = false;
                    executeShortcut (action.row, control);
                    themeKeyDown = false;
                }
                else if (stepEditor != nullptr && stepEditor->isOpen()) stepEditor->dispatchShortcut (action.row);
            }
        }
        syncMidiShortcutMode();
    }
}
