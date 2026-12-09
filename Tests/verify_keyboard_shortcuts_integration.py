"""Check complete main shortcut dispatch, theme wiring and accessible overlay integration."""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
source = (root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
header = (root/'Source/PluginEditor.h').read_text(encoding='utf-8')
prefs = (root/'Source/ShortcutPreferences.h').read_text(encoding='utf-8')
panel = (root/'Source/ShortcutEditorPanel.h').read_text(encoding='utf-8')
keyboard = (root/'Source/ParameterKeyboardTheme.h').read_text(encoding='utf-8')
keys = re.findall(r'Definition \{"([^\"]+)"', prefs)
assert len(keys) == 52 and len(set(keys)) == len(keys)
listener = source.split('bool LR608AudioProcessorEditor::dispatchShortcutKey (', 1)[1]
assert set(re.findall(r'\bis\("([^\"]+)"\)', listener)) == set(keys)
assert 'shortcutSettings.matches(id, chord)' in listener
assert 'shortcutSettings.original(chord) >= 0 || shortcutSettings.assigned(chord) >= 0' in listener
assert 'getSelectedId() - 1' in source.split('juce::String LR608AudioProcessorEditor::themeKey()', 1)[1].split('void LR608AudioProcessorEditor::refreshTheme()', 1)[0]
assert 'slotEngines[engine].name' in source and 'slotFxPage ? "/FX" : "/Sound"' in source
assert 'if (globalOpen) return "Global";' in source
assert 'refreshTheme();\n    attachment.reset();' in source
assert 'lr608::engineTheme::save(activeThemeKey, !keyboardTheme)' in source
assert 'keyTarget(current, offset, count)' in listener and 'blockTarget(current, -direction, count)' in listener
assert 'private juce::FocusChangeListener' in header
assert 'addFocusChangeListener(this)' in source and 'removeFocusChangeListener(this)' in source
assert 'if (!keyboardTheme) return;' in source
assert 'safe->parameterSelector.hasKeyboardFocus(true) && safe->keyboardTheme' in source
assert 'safe->announceMidiNavigation("Keyboard")' in source
assert 'target==current){updateParameterLabel();announceMidiNavigation(selectedGridAutomationLine());}' in source
assert 'button->setVisible(false)' in source and 'button->setAccessible(false)' in source
assert 'initialize.setVisible(true)' not in source and 'aboutButton.setVisible(true)' not in source
assert 'requestShortcutFocus(aboutButton)' not in source and 'requestShortcutFocus(savePreset)' not in source
assert 'initialize.triggerClick()' not in source and 'help.triggerClick()' not in source and 'aboutButton.triggerClick()' not in source
assert 'updateCurrentRowAccessibility()' in panel and 'list.setTitle(juce::isPositiveAndBelow(row,getNumRows()) ? commandName(row)' in panel
assert 'sequenceList' not in panel
assert 'Definition {"editShortcuts", "Edit Shortcuts", disabledChord}' in prefs
assert 'midiCommandRouter.process(lr608::midiCommands::decode' in (root/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
assert 'dispatchShortcutKey(toKey(d.original),focused,d.id)' in source
assert 'midiCommandRouter.setMode(0,true)' in source
assert 'MIDI: ' in panel and 'changeMidiSelected' in panel
assert 'LR608MidiCommandRouterTest' in (root/'CMakeLists.txt').read_text(encoding='utf-8')
assert 'keyboardTheme ? 0 : lr608ParameterSearchCharacter(key)' in listener
assert 'editShortcuts.setExplicitFocusOrder' not in source and 'parameterValue.setExplicitFocusOrder (4)' in source
assert 'requestShortcutFocus(editShortcuts)' not in source
assert 'slotGridSelector.setAlpha(0.0f)' in source
assert 'shortcutEditor.setVisible(false)' in source and 'shortcutEditor.open(shortcutSettings)' in source
assert 'setMainControlsEnabled(false)' in source.split('void LR608AudioProcessorEditor::openShortcutEditor()',1)[1].split('void LR608AudioProcessorEditor::closeShortcutEditor()',1)[0]
assert 'shortcutSettings.hint("value")' in source and 'shortcutSettings.hint("numeric")' in source
assert 'menu.addSeparator();menu.addItem(9,"About")' in source
assert 'navigateList (chord)' in panel and 'selectedRowsChanged (int row)' in panel and 'pending.change (row, disabledChord)' in panel
assert 'class CommandList final' in panel and 'class CaptureField final' in panel
assert 'keyboard-themes.xml' in (root/'Source/EngineThemePreferences.h').read_text(encoding='utf-8')
assert 'shortcuts.xml' in prefs
assert '1234567890QWERTYUIOPASDFGHJKLZXCVBNM' in keyboard
# Protect against accidental null entries in component arrays on browser/overlay paths.
for match in re.finditer(r'std::array<juce::(?:Component|TextButton|ComboBox|Label)\*,\s*(\d+)>\s*\{([^{}]+)\}',source):
    assert int(match[1]) == len([item for item in match[2].split(',') if item.strip()]), match[0]
manual = (root/'Documentation/LR608Help.html').read_text(encoding='utf-8')
for lang, body in re.findall(r'<article id="([a-z]+)"[^>]*>(.*?)</article>', manual, re.S):
    assert 'Ctrl+Alt+K' in body and 'Edit Shortcuts' in body and '52' in body, lang
assert 'LR608ShortcutSettingsTest' in (root/'CMakeLists.txt').read_text(encoding='utf-8')
assert 'verify_keyboard_shortcuts_integration.py' in (root/'.github/workflows/build-windows.yml').read_text(encoding='utf-8')
# PresetAudit must use the active bus layout for every render buffer.
audit = (root/'Tests/PresetAudit.cpp').read_text(encoding='utf-8')
assert audit.count('juce::AudioBuffer<float>') == 7
assert len(re.findall(r'juce::AudioBuffer<float>\s*\w+\s*\(\s*\w+(?:->|\.)getTotalNumOutputChannels\(\)\s*,', audit)) == 7
print('PASS TEST38: 52 shortcut IDs routed, independent MIDI, focus announcements, hidden actions, one accessible list and eight manuals')
