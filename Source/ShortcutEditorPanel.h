// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutPreferences.h"
#include "ScreenReaderAnnouncer.h"
#include <functional>

namespace lr608::shortcuts
{
// Read-only capture field. Override the native text handler as well as
// listening for keys, so a native TextEditor cannot swallow Ctrl/Alt chords.
class CaptureField final : public juce::TextEditor
{
public:
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    { return onKey ? onKey (key) : true; }
};
// A hosted JUCE ListBox may receive the key in its own handler before
// component listeners. Route navigation explicitly at both entry points.
class CommandList final : public juce::ListBox
{
public:
    using juce::ListBox::ListBox;
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (onKey && onKey (key)) return true;
        return juce::ListBox::keyPressed (key);
    }
};
class EditorPanel final : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    EditorPanel()
    {
        setTitle ("Edit Shortcuts");
        setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        heading.setText ("Edit Shortcuts", juce::dontSendNotification);
        instructions.setText ("Enter: key or MIDI learn. Delete: key off. Shift+Delete: MIDI off. Alt+S: search.", juce::dontSendNotification);
        list.setModel (this);
        list.setWantsKeyboardFocus (true);
        list.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &list); };
        list.setTitle ("Commands and assigned shortcuts"); // replaced by the selected row on open
        list.setMultipleSelectionEnabled (false);
        list.setRowHeight (28);
        capture.setTitle ("Press new shortcut");
        capture.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &capture); };
        capture.setReadOnly (true);
        capture.setPopupMenuEnabled (false);
        capture.setText ("Press new shortcut. Escape cancels.", false);
        changeButton.onClick = [this] { beginCapture(); };
        midiLearnButton.onClick = [this] { beginCapture (false, true); };
        midiClearButton.onClick = [this] { changeMidiSelected ({}); };
        midiModeButton.onClick = [this] { cycleMidiMode(); };
        midiConsumeButton.onClick = [this] { toggleMidiConsume(); };
        disableButton.onClick = [this] { disableSelected(); };
        resetButton.onClick = [this] { resetSelected(); };
        resetAllButton.setDescription ("Reset every keyboard shortcut and clear all MIDI assignments");
        resetAllButton.onClick = [this] { pending.reset(); refresh(); report ("All shortcuts reset. Press OK to save or Cancel to discard."); };
        saveFileButton.onClick = [this] { if (onFile) onFile(true, pending); };
        loadFileButton.onClick = [this] { if (onFile) onFile(false, pending); };
        toggleAllButton.onClick = [this] { pending.enabled = !pending.enabled; refresh(); report(pending.enabled ? "Shortcuts enabled. Press OK to save." : "Shortcuts disabled. Press OK to save."); };
        clearAllButton.onClick = [this] { pending.clear(); refresh(); report("All assignments cleared. Press OK to save or Cancel to discard."); };
        okButton.onClick = [this] { if (onSave && onSave (pending)) { if (onClose) onClose(); } else report ("Could not save shortcuts"); };
        cancelButton.onClick = [this] { if (onClose) onClose(); };
        for (auto* component : std::array<juce::Component*, 18> { &heading, &instructions, &list, &capture,
                  &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton, &midiLearnButton, &midiClearButton, &midiModeButton, &midiConsumeButton, &saveFileButton, &loadFileButton, &toggleAllButton, &clearAllButton })
        {
            addAndMakeVisible (*component);
            component->addKeyListener (this);
        }
        heading.setAccessible (false);
        instructions.setAccessible (false);
        addAndMakeVisible (status);
        status.setTitle ("Shortcut editor status");
        capture.setVisible (false);
    }
    ~EditorPanel() override { list.setModel (nullptr); }
    std::function<bool (const Settings&)> onSave;
    std::function<void()> onClose;
    std::function<void()> onCaptureChanged;
    std::function<void(bool, const Settings&)> onFile;
    void fileFinished(const Settings* loaded, const juce::String& message, bool saving)
    {
        if (!isShowing()) return;
        if (loaded != nullptr) { pending = *loaded; refresh(); }
        focus(saving ? static_cast<juce::Component&>(saveFileButton) : static_cast<juce::Component&>(loadFileButton));
        if (message.isNotEmpty()) report(message);
    }
    bool isMidiLearning() const { return isShowing() && capturing; }
    void acceptMidi (midiCommands::Event event)
    {
        if (!isMidiLearning()) return;
        using namespace midiCommands;
        if (lookup)
        {
            int row = -1;
            const int count = static_cast<int> (definitions.size());
            const int start = selectedCommand();
            for (int i = 1; i <= count; ++i)
            {
                const int candidate = (start + i + count) % count;
                if (same (pending.getMidi (candidate), event)) { row = candidate; break; }
            }
            if (row < 0) { report ("No matching MIDI assignment"); if (onCaptureChanged) onCaptureChanged(); return; }
            activeList().selectRow (row - offset());
            activeList().scrollToEnsureRowIsOnscreen (row - offset());
            finishCapture(); report (commandName (row)); return;
        }
        const int row = captureRow;
        if (row < 0) { finishCapture(); return; }
        const auto old = pending.getMidi (row);
        MidiBinding b {event.kind, event.channel, event.number, continuous (event.kind) ? nextLearnMode : trigger, false};
        if (old.kind != none) { b.consume = old.consume; if (continuous (b.kind) && continuous (old.kind)) b.mode = old.mode; }
        if (b.kind == cc && b.number >= 120) b.consume = false;
        const auto error = pending.changeMidi (row, b);
        if (error.isNotEmpty()) { report (error); if (onCaptureChanged) onCaptureChanged(); return; }
        nextLearnMode = trigger;
        activeList().selectRow (row - offset());
        refresh(); finishCapture(); report (commandName (row) + ". Press OK to save.");
    }
    void open (const Settings& settings)
    {
        pending = settings;
        toggleAllButton.setButtonText(pending.enabled ? "Disable Shortcuts" : "Enable Shortcuts");
        capturing = false;
        midiOnly = false;
        nextLearnMode = midiCommands::trigger;
        capture.setVisible (false);
        status.setText (pending.enabled ? "" : "Shortcuts disabled. Alt+Shift+F remains available.", juce::dontSendNotification);
        list.updateContent();
        list.selectRow (0);
        updateCurrentRowAccessibility();
        setVisible (true);
        toFront (false);
        focus (list);
        // Refresh after the overlay has become visible and the host has
        // processed the focus change, as for the main preset browser.
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EditorPanel> (this)]
        {
            if (safe == nullptr || ! safe->isShowing() || safe->capturing) return;
            auto* current = juce::Component::getCurrentlyFocusedComponent();
            if (current == nullptr || ! safe->isParentOf (current))
                focus (safe->list);
            if (safe->activeList().hasKeyboardFocus (true))
                safe->announceSelectedRow();
        });
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour::fromRGB (0x2a, 0x30, 0x35));
        g.setColour (juce::Colour::fromRGB (0xe0, 0x8e, 0x38));
        g.drawRect (getLocalBounds(), 2);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        heading.setBounds (r.removeFromTop (32));
        instructions.setBounds (r.removeFromTop (34));
        auto bottom = r.removeFromBottom (38);
        const auto buttonWidth = bottom.getWidth() / 6;
        for (auto* button : std::array<juce::TextButton*, 6> { &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton })
            button->setBounds (bottom.removeFromLeft (buttonWidth).reduced (3));
        auto filesRow = r.removeFromBottom(34);
        const int fileWidth = filesRow.getWidth()/4;
        for (auto* button : { &saveFileButton, &loadFileButton, &toggleAllButton, &clearAllButton })
            button->setBounds(filesRow.removeFromLeft(fileWidth).reduced(3));
        auto midiRow = r.removeFromBottom (34);
        const int midiWidth = midiRow.getWidth() / 4;
        for (auto* button : std::array<juce::TextButton*, 4> { &midiLearnButton, &midiClearButton, &midiModeButton, &midiConsumeButton })
            button->setBounds (midiRow.removeFromLeft (midiWidth).reduced (3));
        status.setBounds (r.removeFromBottom (52));
        capture.setBounds (r.removeFromBottom (36).reduced (2));
        list.setBounds (r);
    }
private:
    Settings pending;
    bool capturing = false, lookup = false, midiOnly = false;
    unsigned nextLearnMode = midiCommands::trigger;
    int captureRow = -1;
    juce::Label heading, instructions, status;
    CommandList list;
    CommandList& activeList() { return list; }
    int offset() const { return 0; }
    int activeCount() const { return static_cast<int>(definitions.size()); }
    int selectedCommand() { return list.getSelectedRow(); }
    CaptureField capture;
    juce::TextButton saveFileButton{"Save Shortcuts"}, loadFileButton{"Load Shortcuts"}, toggleAllButton{"Disable Shortcuts"}, clearAllButton{"Clear All Shortcuts"};
    juce::TextButton midiLearnButton {"MIDI Learn"}, midiClearButton {"Clear MIDI"}, midiModeButton {"MIDI Mode"}, midiConsumeButton {"Consume MIDI"};
    juce::TextButton changeButton {"Change"}, disableButton {"Disable key"}, resetButton {"Reset key"}, resetAllButton {"Reset All Shortcuts"}, okButton {"OK"}, cancelButton {"Cancel"};
    int getNumRows() override { return static_cast<int>(definitions.size()); }
    juce::String getNameForRow (int row) override { return commandName (row); }
    juce::String commandName (int row)
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (definitions.size()))) return {};
        const auto& d = definitions[static_cast<size_t> (row)];
        const auto chord = pending.get (row);
        return juce::String (d.name) + (juce::String(d.id)=="soundLayerFiles" ? " (Alt+Shift+F always available)" : "") + ", Keyboard: "
            + (d.original == disabledChord && chord == disabledChord ? juce::String ("Unassigned") : name (chord))
            + ", MIDI: " + midiName (pending.getMidi (row));
    }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    { paintCommand (row, g, w, h, selected); }
    void paintCommand (int row, juce::Graphics& g, int w, int h, bool selected)
    {
        g.fillAll (selected ? juce::Colour::fromRGB (0xe0, 0x8e, 0x38) : juce::Colour::fromRGB (0x2a, 0x30, 0x35));
        g.setColour (selected ? juce::Colours::black : juce::Colours::white);
        g.setFont (15.0f);
        g.drawFittedText (commandName (row), 6, 0, w - 12, h, juce::Justification::centredLeft, 1);
    }
    // NVDA read-current-line queries the focused ListBox itself. Its accessible
    // name must reflect the selected row, even when no speech event is pending.
    void updateCurrentRowAccessibility()
    {
        const auto row = list.getSelectedRow();
        list.setTitle(juce::isPositiveAndBelow(row,getNumRows()) ? commandName(row) : juce::String("Commands"));
    }
    void selectedRowsChanged (int row) override
    {
        updateCurrentRowAccessibility();
        if (isShowing() && !capturing && list.hasKeyboardFocus(true) && juce::isPositiveAndBelow(row,getNumRows()))
            report(commandName(row));
    }
    void announceSelectedRow()
    {
        updateCurrentRowAccessibility();
        if (selectedCommand() >= 0) report (commandName (selectedCommand()));
    }
    bool navigateList (Chord chord)
    {
        if (chord.mods != 0) return false;
        auto& list = activeList();
        if (chord.code == K::leftKey || chord.code == K::rightKey) return true;
        const auto count = activeCount();
        if (count <= 0) return false;
        const auto row = list.getSelectedRow();
        int target = row;
        if (chord.code == K::upKey) target = row - 1;
        else if (chord.code == K::downKey) target = row + 1;
        else if (chord.code == K::homeKey) target = 0;
        else if (chord.code == K::endKey) target = count - 1;
        else if (chord.code == K::pageUpKey) target = row - juce::jmax (1, list.getHeight() / list.getRowHeight());
        else if (chord.code == K::pageDownKey) target = row + juce::jmax (1, list.getHeight() / list.getRowHeight());
        else return false;
        target = juce::jlimit (0, count - 1, target);
        if (target != row)
        {
            list.selectRow (target);
            list.scrollToEnsureRowIsOnscreen (target);
        }
        return true; // Consume the navigation key even at silent boundaries.
    }
    void returnKeyPressed (int) override { beginCapture(); }
    void refresh() { toggleAllButton.setButtonText(pending.enabled ? "Disable Shortcuts" : "Enable Shortcuts"); list.updateContent(); updateCurrentRowAccessibility(); list.repaint(); }
    static void focus (juce::Component& target)
    {
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        target.grabKeyboardFocus();
        if (auto* handler = target.getAccessibilityHandler()) handler->grabFocus();
    }
    void report (const juce::String& text)
    {
        status.setText (text, juce::dontSendNotification);
        lr608::announceToActiveScreenReader (status, text);
    }
    void beginCapture (bool search = false, bool onlyMidi = false)
    {
        if (! search && selectedCommand() < 0) return;
        capturing = true;
        captureRow = selectedCommand();
        lookup = search;
        midiOnly = onlyMidi;
        capture.setVisible (true);
        capture.setTitle (search ? "Search by keyboard or MIDI" : onlyMidi ? "MIDI Learn" : "Press new shortcut or send MIDI");
        capture.setDescription ("Escape cancels acquisition.");
        capture.setText (search ? "Press shortcut or send MIDI to find. Escape cancels." : onlyMidi ? "Send MIDI. Escape cancels." : "Press new shortcut or send MIDI. Escape cancels.", false);
        focus (capture);
        if (onCaptureChanged) onCaptureChanged();
    }
    void finishCapture()
    {
        capturing = false;
        capture.setVisible (false);
        if (onCaptureChanged) onCaptureChanged();
        updateCurrentRowAccessibility();
        focus (activeList());
    }
    void changeMidiSelected (MidiBinding b)
    {
        const int row = selectedCommand();
        if (row < 0) return;
        const auto error = pending.changeMidi (row, b);
        refresh(); report (error.isEmpty() ? commandName (row) + ". Press OK to save." : error);
    }
    void cycleMidiMode()
    {
        const int row = selectedCommand(); if (row < 0) return;
        auto b = pending.getMidi (row);
        if (b.kind == midiCommands::none)
        {
            nextLearnMode = (nextLearnMode + 1) % 4;
            constexpr const char* modes[] = {"Trigger", "Increment", "Decrement", "Release"};
            report ("Next MIDI Learn mode: " + juce::String (modes[nextLearnMode]));
            return;
        }
        if (!midiCommands::continuous (b.kind)) { report ("MIDI mode is for continuous controllers"); return; }
        // Skip unavailable modes instead of leaving the user stuck on a conflict.
        for (unsigned i = 1; i < 4; ++i)
        {
            auto proposed = b;
            proposed.mode = (b.mode + i) % 4;
            if (pending.changeMidi (row, proposed).isEmpty())
            { refresh(); report (commandName (row) + ". Press OK to save."); return; }
        }
        report ("No other MIDI mode is available");
    }
    void toggleMidiConsume()
    {
        const int row = selectedCommand(); if (row < 0) return;
        auto b = pending.getMidi (row);
        if (b.kind == midiCommands::none) { report ("Learn a MIDI assignment first"); return; }
        b.consume = !b.consume;
        changeMidiSelected (b);
    }
    void disableSelected()
    {
        const auto row = selectedCommand();
        if (row < 0) return;
        const auto error = pending.change (row, disabledChord);
        refresh();
        report (error.isEmpty() ? commandName (row) + ". Press OK to save." : error);
    }
    void resetSelected()
    {
        const auto row = selectedCommand();
        if (row < 0) return;
        const auto error = pending.change (row, definitions[static_cast<size_t> (row)].original);
        refresh();
        report (error.isEmpty() ? "Default restored. Press OK to save." : error);
    }
    bool keyPressed (const juce::KeyPress& key, juce::Component* source) override
    {
        const auto chord = fromKey (key);
        if (capturing && (source == &capture || capture.isParentOf (source)))
        {
            if (chord.code == K::escapeKey && chord.mods == 0) { finishCapture(); announceSelectedRow(); return true; }
            if (chord.code == K::tabKey && (chord.mods == 0 || chord.mods == shift)) { finishCapture(); announceSelectedRow(); return true; }
            if (midiOnly) return true;
            if (lookup)
            {
                const int row = pending.assigned(chord);
                if (row < 0) { report ("No command assigned to " + name (chord)); return true; }
                activeList().selectRow (row - offset());
                activeList().scrollToEnsureRowIsOnscreen (row - offset());
                finishCapture();
                report (commandName (row));
                return true;
            }
            const int row = captureRow;
            const auto error = pending.change (row, chord);
            if (error.isNotEmpty()) { report (error); return true; }
            refresh();
            finishCapture();
            report ("Assigned " + name (chord) + ". Press OK to save.");
            return true;
        }
        const bool fromGeneral = source == &list || list.isParentOf (source);
        if (chord == Chord {'S', alt}) { beginCapture (true); return true; }
        if (chord.code == K::escapeKey && chord.mods == 0) { if (onClose) onClose(); return true; }
        if (chord.code == K::tabKey && (chord.mods == 0 || chord.mods == shift))
        {
            std::array<juce::Component*, 15> stops { &list, &changeButton, &disableButton, &resetButton, &resetAllButton, &midiLearnButton, &midiClearButton, &midiModeButton, &midiConsumeButton, &saveFileButton, &loadFileButton, &toggleAllButton, &clearAllButton, &okButton, &cancelButton };
            int current = 0;
            for (int i = 0; i < static_cast<int> (stops.size()); ++i)
                if (stops[static_cast<size_t> (i)] == source || stops[static_cast<size_t> (i)]->isParentOf (source)) current = i;
            const int count = static_cast<int>(stops.size());
            const auto next = (current + (chord.mods == shift ? count - 1 : 1)) % count;
            focus (*stops[static_cast<size_t> (next)]);
            if (next == 0) announceSelectedRow();
            return true;
        }
        if (fromGeneral && navigateList (chord)) return true;
        if (fromGeneral && chord.code == K::deleteKey && chord.mods == shift) { changeMidiSelected ({}); return true; }
        if (fromGeneral && chord.code == K::returnKey && chord.mods == shift) { beginCapture (false, true); return true; }
        if (fromGeneral && chord.code == K::deleteKey && chord.mods == 0) { disableSelected(); return true; }
        if (fromGeneral && chord.code == K::returnKey && chord.mods == 0) { beginCapture(); return true; }
        if (auto* button = dynamic_cast<juce::Button*> (source))
            if ((chord.code == K::returnKey || chord.code == K::spaceKey) && chord.mods == 0) { button->triggerClick(); return true; }
        if (fromGeneral && chord.code == K::spaceKey) return true;
        return chord.mods != 0; // Do not leak shortcut gestures to the host while editing.
    }
};
}
