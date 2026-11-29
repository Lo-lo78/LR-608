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
assert len(keys) == 43 and len(set(keys)) == len(keys)
listener = source.split('bool LR608AudioProcessorEditor::keyPressed (', 1)[1]
assert set(re.findall(r'\bis\("([^\"]+)"\)', listener)) == set(keys)
assert 'shortcutSettings.matches(id, chord)' in listener
assert 'shortcutSettings.original(chord) >= 0 || shortcutSettings.assigned(chord) >= 0' in listener
assert 'getSelectedId() - 1' in source.split('juce::String LR608AudioProcessorEditor::themeKey()', 1)[1].split('void LR608AudioProcessorEditor::refreshTheme()', 1)[0]
assert 'slotEngines[engine].name' in source and 'slotFxPage ? "/FX" : "/Sound"' in source
assert 'if (globalOpen) return "Global";' in source
assert 'refreshTheme();\n    attachment.reset();' in source
assert 'lr608::engineTheme::save(activeThemeKey, !keyboardTheme)' in source
assert 'keyTarget(current, offset, count)' in listener and 'blockTarget(current, -direction, count)' in listener
assert 'if (inGrid && safe->keyboardTheme)' in source
assert 'keyboardTheme ? 0 : lr608ParameterSearchCharacter(key)' in listener
assert 'editShortcuts.setExplicitFocusOrder(5)' in source and 'parameterValue.setExplicitFocusOrder (4)' in source
assert 'requestShortcutFocus(editShortcuts)' in source
assert 'shortcutEditor.setVisible(false)' in source and 'shortcutEditor.open(shortcutSettings)' in source
assert 'setMainControlsEnabled(false)' in source.split('void LR608AudioProcessorEditor::openShortcutEditor()',1)[1].split('void LR608AudioProcessorEditor::closeShortcutEditor()',1)[0]
assert 'shortcutSettings.hint("value")' in source and 'shortcutSettings.hint("numeric")' in source
assert 'aboutButton.setButtonText("About" +' in source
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
    assert 'Ctrl+Alt+K' in body and 'Edit Shortcuts' in body and '43' in body, lang
assert 'LR608ShortcutSettingsTest' in (root/'CMakeLists.txt').read_text(encoding='utf-8')
assert 'verify_keyboard_shortcuts_integration.py' in (root/'.github/workflows/build-windows.yml').read_text(encoding='utf-8')
print('PASS TEST37: all 43 shortcut IDs routed, engine themes, focus, live hints, accessible list and eight manuals')
