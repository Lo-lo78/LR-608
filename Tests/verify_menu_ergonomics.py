#!/usr/bin/env python3
"""Source guards for TEST40.5. Runtime focus, NVDA and native menus require Windows."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
editor=(root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
header=(root/'Source/PluginEditor.h').read_text(encoding='utf-8')
prefs=(root/'Source/ShortcutPreferences.h').read_text(encoding='utf-8')
panel=(root/'Source/ShortcutEditorPanel.h').read_text(encoding='utf-8')
def section(a,b): return editor.split(a,1)[1].split(b,1)[0]
filemenu=section('void LR608AudioProcessorEditor::showFileMenu(bool keyboard)', 'void LR608AudioProcessorEditor::chooseSoundLayerFile(')
actions=section('void LR608AudioProcessorEditor::showMouseActions(bool keyboard)', 'void LR608AudioProcessorEditor::selectParameter()')
help_menu=section('void LR608AudioProcessorEditor::showHelpLanguageMenu(bool keyboard)', 'void LR608AudioProcessorEditor::openHelp(')
for title in ['Edit Shortcuts','Save Shortcuts','Load Shortcuts','Disable Shortcuts','Enable Shortcuts','Clear All Shortcuts','Reset All Shortcuts']:
    assert title in filemenu and title in panel, title
    assert (title in actions) == (title=='Edit Shortcuts'), title
assert 'Reset Sound to Loaded Preset' in actions and 'Reset Sound to Loaded Preset' not in filemenu
assert 'menu.addSeparator();menu.addItem(9,"About")' in help_menu
assert 'juce::TextButton editShortcuts' not in header and 'juce::TextButton aboutButton' not in header
assert 'slotGridSelector.setAlpha(0.0f)' in editor and 'slotGridSelector.setWantsKeyboardFocus(true)' in editor
assert 'slotGridSelector.setBounds(slotSelector.getBounds())' in editor
assert 'slotValue.setBounds(modeRow.removeFromRight(222)' in editor
for title in ['SLOT','ENGINE','LAYER','MIDI NOTE','MIDI CHOKE TRIGGER','MIDI CHOKE TARGET','ROLL DIVISION','ROLL SHUFFLE','ROLL 2nd HIT Velocity.Reduction','OUTPUT']:
    assert '"'+title+'"' in section('const char* headings[]', 'void LR608AudioProcessorEditor::resized()')
assert 'mouseSave.setButtonText("Save Preset")' in editor
assert 'mouseResetSound.setButtonText("Reset Sounds")' in editor
assert 'Definition {"actionsMenu", "Actions menu", {\'A\', alt | shift}}' in prefs
assert 'Alt+Shift+F is reserved for File' in prefs
assert "forcedID == nullptr && chord == lr608::shortcuts::Chord{'F', lr608::shortcuts::alt | lr608::shortcuts::shift}" in editor
assert 'return enabled && chord != disabledChord' in prefs
assert 'router.configure (enabled ? midiValues : decltype(midiValues){}, scopes)' in prefs
assert 'void clear() { values.fill(disabledChord); midiValues.fill(MidiBinding{}); }' in prefs
assert 'xml.setAttribute("enabled", enabled ? 1 : 0)' in prefs
assert 'if(!valid)message="Invalid shortcut file. Assignments unchanged"' in editor
assert 'else if(fromEditor){useLoaded=true;' in editor
assert 'pending = *loaded; refresh();' in panel
assert 'std::array<juce::Component*, 15> stops' in panel
assert 'safe->shortcutReturnFocus=focus' in filemenu and 'safe->shortcutReturnFocus=focus' in actions
print('PASS TEST40.5: menu placement, fixed recovery key, shortcut snapshots, labelled visual controls and native grid preservation')
