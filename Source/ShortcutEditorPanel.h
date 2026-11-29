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
        heading.setText ("Edit Shortcuts - Main window", juce::dontSendNotification);
        instructions.setText ("Enter: change. Delete: disable. Alt+S: search. OK saves; Cancel discards.", juce::dontSendNotification);
        list.setModel (this);
        list.setWantsKeyboardFocus (true);
        list.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &list); };
        list.setTitle ("Commands and assigned shortcuts");
        list.setMultipleSelectionEnabled (false);
        list.setRowHeight (28);
        capture.setTitle ("Press new shortcut");
        capture.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &capture); };
        capture.setReadOnly (true);
        capture.setPopupMenuEnabled (false);
        capture.setText ("Press new shortcut. Escape cancels.", false);
        changeButton.onClick = [this] { beginCapture(); };
        disableButton.onClick = [this] { disableSelected(); };
        resetButton.onClick = [this] { resetSelected(); };
        resetAllButton.onClick = [this] { pending.reset(); refresh(); report ("All shortcuts reset. Press OK to save or Cancel to discard."); };
        okButton.onClick = [this] { if (onSave && onSave (pending)) { if (onClose) onClose(); } else report ("Could not save shortcuts"); };
        cancelButton.onClick = [this] { if (onClose) onClose(); };
        for (auto* component : std::array<juce::Component*, 10> { &heading, &instructions, &list, &capture,
                  &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton })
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
    void open (const Settings& settings)
    {
        pending = settings;
        capturing = false;
        capture.setVisible (false);
        status.setText ("", juce::dontSendNotification);
        list.updateContent();
        list.selectRow (0);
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
            if (safe->list.hasKeyboardFocus (true))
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
        status.setBounds (r.removeFromBottom (52));
        capture.setBounds (r.removeFromBottom (36).reduced (2));
        list.setBounds (r);
    }
private:
    Settings pending;
    bool capturing = false, lookup = false;
    juce::Label heading, instructions, status;
    CommandList list;
    CaptureField capture;
    juce::TextButton changeButton {"Change"}, disableButton {"Disable selected"}, resetButton {"Reset selected"}, resetAllButton {"Reset all"}, okButton {"OK"}, cancelButton {"Cancel"};
    int getNumRows() override { return static_cast<int> (definitions.size()); }
    juce::String getNameForRow (int row) override
    {
        if (! juce::isPositiveAndBelow (row, getNumRows())) return {};
        const auto& d = definitions[static_cast<size_t> (row)];
        return juce::String (d.name) + ", " + name (pending.get (row));
    }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        g.fillAll (selected ? juce::Colour::fromRGB (0xe0, 0x8e, 0x38) : juce::Colour::fromRGB (0x2a, 0x30, 0x35));
        g.setColour (selected ? juce::Colours::black : juce::Colours::white);
        g.setFont (15.0f);
        g.drawFittedText (getNameForRow (row), 6, 0, w - 12, h, juce::Justification::centredLeft, 1);
    }
    void selectedRowsChanged (int row) override
    {
        if (isShowing() && ! capturing && list.hasKeyboardFocus (true)
            && juce::isPositiveAndBelow (row, getNumRows()))
            report (getNameForRow (row));
    }
    void announceSelectedRow()
    {
        const auto row = list.getSelectedRow();
        if (juce::isPositiveAndBelow (row, getNumRows()))
            report (getNameForRow (row));
    }
    bool navigateList (Chord chord)
    {
        if (chord.mods != 0) return false;
        const auto count = getNumRows();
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
    void refresh() { list.updateContent(); list.repaint(); }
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
    void beginCapture (bool search = false)
    {
        if (! search && list.getSelectedRow() < 0) return;
        capturing = true;
        lookup = search;
        capture.setVisible (true);
        capture.setTitle (search ? "Search by shortcut" : "Press new shortcut");
        capture.setText (search ? "Press shortcut to find. Escape cancels." : "Press new shortcut. Escape cancels.", false);
        focus (capture);
    }
    void finishCapture()
    {
        capturing = false;
        capture.setVisible (false);
        focus (list);
    }
    void disableSelected()
    {
        const auto row = list.getSelectedRow();
        if (row < 0) return;
        const auto error = pending.change (row, disabledChord);
        refresh();
        report (error.isEmpty() ? juce::String (definitions[static_cast<size_t> (row)].name) + ", Disabled. Press OK to save." : error);
    }
    void resetSelected()
    {
        const auto row = list.getSelectedRow();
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
            if (lookup)
            {
                const auto row = pending.assigned (chord);
                if (row < 0) { report ("No command assigned to " + name (chord)); return true; }
                list.selectRow (row);
                finishCapture();
                report (getNameForRow (row));
                return true;
            }
            const int row = list.getSelectedRow();
            const auto error = pending.change (row, chord);
            if (error.isNotEmpty()) { report (error); return true; }
            refresh();
            finishCapture();
            report ("Assigned " + name (chord) + ". Press OK to save.");
            return true;
        }
        if (chord == Chord {'S', alt}) { beginCapture (true); return true; }
        if (chord.code == K::escapeKey && chord.mods == 0) { if (onClose) onClose(); return true; }
        if (chord.code == K::tabKey && (chord.mods == 0 || chord.mods == shift))
        {
            std::array<juce::Component*, 7> stops { &list, &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton };
            int current = 0;
            for (int i = 0; i < static_cast<int> (stops.size()); ++i)
                if (stops[static_cast<size_t> (i)] == source || stops[static_cast<size_t> (i)]->isParentOf (source)) current = i;
            const auto next = (current + (chord.mods == shift ? 6 : 1)) % 7;
            focus (*stops[static_cast<size_t> (next)]);
            if (next == 0) announceSelectedRow();
            return true;
        }
        if ((source == &list || list.isParentOf (source)) && navigateList (chord)) return true;
        if ((source == &list || list.isParentOf (source)) && chord.code == K::deleteKey && chord.mods == 0) { disableSelected(); return true; }
        if ((source == &list || list.isParentOf (source)) && chord.code == K::returnKey && chord.mods == 0) { beginCapture(); return true; }
        if (auto* button = dynamic_cast<juce::Button*> (source))
            if ((chord.code == K::returnKey || chord.code == K::spaceKey) && chord.mods == 0) { button->triggerClick(); return true; }
        if ((source == &list || list.isParentOf (source)) && chord.code == K::spaceKey) return true;
        return chord.mods != 0; // Do not leak shortcut gestures to the host while editing.
    }
};
}
