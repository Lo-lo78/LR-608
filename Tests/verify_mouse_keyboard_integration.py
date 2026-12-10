#!/usr/bin/env python3
"""Source-level integration guard; not a substitute for JUCE/NVDA runtime tests."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
editor=(root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
mouse=(root/'Source/MouseUI.cpp').read_text(encoding='utf-8')
header=(root/'Source/PluginEditor.h').read_text(encoding='utf-8')
def section(source, start, end):
    return source.split(start,1)[1].split(end,1)[0]
selection=section(editor,'void LR608AudioProcessorEditor::selectMouseParameter(', 'void LR608AudioProcessorEditor::restoreMouseGridFocus()')
assert selection.index('parameterValue.hideTextBox(false)') < selection.index('setListIndex(')
assert 'setSelectedParameter(id, false)' in selection and 'parameterSelector.grabKeyboardFocus()' in selection
assert '!parameterSelector.hasKeyboardFocus(true)' in selection
assert 'knob->setWantsKeyboardFocus (false)' in mouse and 'knob->setAccessible(false)' in mouse
assert 'box->addMouseListener(this, true)' in editor and 'box->removeMouseListener(this)' in editor
slot_click=section(editor,'void LR608AudioProcessorEditor::mouseDown(', 'void LR608AudioProcessorEditor::focusGained')
assert 'selectedSlotColumn = i' in slot_click and 'slotGridSelector.grabKeyboardFocus()' in slot_click
refresh=section(editor,'void LR608AudioProcessorEditor::refreshMouseGrid()', 'bool LR608AudioProcessorEditor::mouseInteractionActive()')
assert 'if (context != mouseGridContext)' in refresh and 'knobGrid->clearEntries();' in refresh
assert refresh.index('if (context != mouseGridContext)') < refresh.index('knobGrid->clearEntries();')
assert 'if (same && ! accentChanged)' in mouse and 'newEntries[i].sectionName != entries[i].sectionName' in mouse
assert 'const auto focused = selected;' in mouse and 'viewport.setViewPosition' in mouse
assert 'if (!userDragging) return;' in mouse and '!lr608::isEngineSelectorId(parameterID)' in mouse
assert 'void editorAboutToBeHidden(juce::TextEditor* editor) override' in mouse
assert 'juce::Label::editorAboutToBeHidden(editor);' in mouse
assert 'juce::Label::editorHidden(' not in mouse
label=section(mouse,'void editorAboutToBeHidden(', 'std::function<void()> onFinished;')
assert 'juce::MessageManager::callAsync' in label and 'SafePointer<CardValueLabel>' in label
assert 'safe->onFinished()' in label
assert 'safe->contextMenuOpen = false;' in mouse and 'safe->onInteractionEnded()' in mouse
assert 'juce::ScopedValueSetter<bool> guard(applyingMouseValue, true)' in mouse
assert 'parameterAttachmentChanging || mouseInteractionActive()' in editor
assert 'beginChangeGesture()' in mouse and 'setValueNotifyingHost' in mouse and 'endChangeGesture()' in mouse
assert 'Toggle automation envelope' in mouse and 'toggleHostAutomationEnvelope(p, &parameterSelector)' in editor
assert 'if (!isShowing() || soundFileDialogOpen || mouseInteractionActive()) return 0;' in editor
assert 'mouseInteractionActive()\n        ||juce::Component::getCurrentlyModalComponent()!=nullptr' in editor
restore=section(editor,'void LR608AudioProcessorEditor::restoreMouseGridFocus()', 'void LR608AudioProcessorEditor::restoreMenuFocus(')
assert 'peer->isFocused()' in restore and '!knobGrid->isParentOf(focused)' in restore
assert 'slotNameReturnFocus' in editor and 'slotNameReturnFocus' in header
assert 'menu.addSubMenu("Edit MIDI Note / Layers", layers, !globalOpen)' in editor
assert 'if(is("actionsMenu")){showMouseActions(true);return true;}' in editor
assert 'safe->copyMidiKey(false,note)' in editor and 'safe->pasteMidiKey(note)' in editor
assert 'safe->clearCurrentMidiLayer(note)' in editor and 'safe->clearMidiKey(note)' in editor
assert 'explicitNote<0 && !requireMidiKeyboardMode()' in editor
assert 'if(is("copy") || is("copyAlt")){copyMidiKey(false);return true;}' in editor
assert 'return false; // let REAPER close the FX window' in editor
# Tree traversal reassigns the cursor from getSubItem(), which returns the base type.
folder_selection=section(editor,'void LR608AudioProcessorEditor::selectFolderInTree(', 'void LR608AudioProcessorEditor::navigatePresetFolder(')
assert 'juce::TreeViewItem* item = presetFolderTreeRoot.get();' in folder_selection
print('PASS TEST40.3: source guards for shared selection, mouse focus, menu context, gesture routing and accessible layer actions')
