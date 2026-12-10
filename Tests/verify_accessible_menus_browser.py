#!/usr/bin/env python3
"""TEST40.6 source regression guards; actual UIA speech requires Windows/NVDA."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
e=(r/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
h=(r/'Source/AccessibleCommandMenu.h').read_text(encoding='utf-8')
p=(r/'Source/PresetManager.cpp').read_text(encoding='utf-8')
def section(a,b): return e.split(a,1)[1].split(b,1)[0]
for label,cmd in [('File','showFileMenu(true)'),('Actions','showMouseActions(true)'),('Help','showHelpLanguageMenu(true)')]:
    assert f'showCommandMenu("{label}"' in e and cmd in e
assert 'if (!keyboard)' in e and 'menu.showMenuAsync(' in section('void LR608AudioProcessorEditor::showCommandMenu(', 'void LR608AudioProcessorEditor::showAccessibleConfirmation(')
assert 'mousePopupOpen=true;' in e and 'accessibleMenu.open(' in e and 'accessibleMenu.handleKey(key)' in e
assert 'setMainControlsEnabled(false)' in section('void LR608AudioProcessorEditor::showCommandMenu(', 'void LR608AudioProcessorEditor::showAccessibleConfirmation(')
assert 'target->grabKeyboardFocus()' in section('void LR608AudioProcessorEditor::showCommandMenu(', 'void LR608AudioProcessorEditor::showAccessibleConfirmation(')
assert 'MenuItemIterator iterator(menu, false)' in h and 'read(*item.subMenu)' in h
assert 'list.setTitle(text)' in h and 'getNameForRow(int row)' in h and 'h->grabFocus()' in h
assert 'code==K::escapeKey' in h and 'finish(0)' in h and 'pages.pop_back()' in h
assert 'row==list.getSelectedRow()' in h and 'search.next(' in h
assert 'if (!e.enabled) return;' in h and 'list.onKey=' in h
assert 'choices.addItem(2,"Cancel")' in e and '},1);' in section('void LR608AudioProcessorEditor::showAccessibleConfirmation(', 'void LR608AudioProcessorEditor::showFileMenu(')
assert 'juce::AlertWindow::showOkCancelBox' not in e
assert 'presetBrowser.onKey=' in e and 'code==juce::KeyPress::backspaceKey||code==juce::KeyPress::leftKey' in e
assert 'code==juce::KeyPress::deleteKey){showPresetDeleteConfirmation()' in e
assert 'juce::File::findFileSystemRoots(roots)' in e
assert 'if(parent==previous||parent==juce::File())presetBrowserAtRoots=true' in e
assert 'presetBrowserEntries[size_t(row)].file==previous' in e
assert 'if(!directory.isDirectory())return out;' in p
assert 'if(!file.existsAsFile()||!file.hasFileExtension("LR608"))' in p
assert 'Factory presets cannot be deleted' in p
assert 'The preset must remain inside the LR-608 folder' in p
assert 'juce::File::isAbsolutePath(relative)' in p
close=section('void LR608AudioProcessorEditor::closePresetBrowser(', 'void LR608AudioProcessorEditor::refreshPresetBrowser(')
assert close.index('restorePatchSnapshot') < close.index('setProperty(presetBrowserDirectoryState')
tab=section('const auto shift=key.getModifiers().isShiftDown();\n    if(code==juce::KeyPress::tabKey', 'if (is("nextPreset"))')
assert 'requestShortcutFocus(parameterValue)' not in tab and 'requestShortcutFocus(slotValue)' not in tab
assert 'focusSlotColumn(selectedSlotColumn)' in tab and 'requestShortcutFocus(parameterSelector)' in tab
assert 'showCommandMenu("Parameter"' in e
print('PASS TEST40.6: keyboard menu routing, native row names, safe confirmations, external browser and two-grid Tab')
