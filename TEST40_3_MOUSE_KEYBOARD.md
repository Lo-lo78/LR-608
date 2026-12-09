# TEST40.3 — Unified mouse and keyboard interaction

Base: LR-608 0.99.36 TEST40.2. VST3 ID Lr68, parameter IDs, Level/Volume curves, DSP, preset serialization, Sound/Layer file formats and all 51 shortcut definitions are unchanged. Only the editor, mouse dashboard, documentation and source checks have been modified.

## Interaction

- The original accessible Alt+D and Alt+L selectors remain the only grid focus owners. A deliberate click on a rotary card selects its parameter and focuses Alt+L; clicking a visual Slot/Engine/Layer/Note/Choke/Roll/Output combo selects its corresponding Alt+D item. No new Tab stops are added.
- Keyboard parameter selection highlights the matching card and reveals it when needed. Mouse clicks do not force dashboard scrolling. Ordinary value/automation updates do not select a different item.
- Same-context dashboard refreshes preserve existing cards, attachments and scroll position. A different Slot/engine/page or kit invalidates the old cards and their pending callbacks. Engine-selector drag commits contextual bank changes on release, to avoid rebuilding a card during its own gesture.
- Numeric card editor: Enter commits, Escape cancels. Closing the editor or parameter menu attempts to return to the canonical parameter grid only if focus has not moved elsewhere. Right-click does not end a nonexistent drag. Keyboard focus is not grabbed while a file dialog is open. MIDI editing/navigation commands are suspended during mouse drags, temporary numeric edits and menus; MIDI audio processing is untouched.
- Right-click > Toggle automation envelope uses the existing REAPER host automation implementation. All knobs still use the same JUCE parameters, host notification and gestures. The volume curve is unchanged from TEST40.1.
- Actions > Edit MIDI Note / Layers exposes Copy, Cut, Paste, Delete selected layer and Delete all layers. These use the selected Slot's MIDI note rather than the last physical MIDI key; keyboard shortcuts retain the original MIDI keyboard editing semantics. Accessible path: Alt+Shift+F > More actions (MIDI Note / Layers) > Edit MIDI Note / Layers. Slot report and MIDI keyboard editing are also in Actions.
- Rename restores the previous focus control when possible. Sound/Layer and Actions menus remember the opening focus and check the Slot context before acting.

## Runtime test checklist (Windows, REAPER, NVDA)

1. Alt+D, move through all ten Slot cells, open Value and change values; confirm silent boundaries and unchanged Tab order. Mouse-select a visual combo and verify the corresponding Alt+D cell after closing its popup.
2. Alt+L, Standard and Keyboard modes: navigate several off-screen parameters; confirm corresponding knob highlight and scroll. Click a different knob; use Alt+Up/Down, numeric edit and NVDA+Up to verify the selected parameter.
3. Drag Level/Volume while recording REAPER automation; confirm audio and readouts follow the curve. Play back an envelope; verify no focus theft, unexpected scroll or duplicate announcements. Right-click a parameter and toggle its envelope; compare Ctrl+Shift+A.
4. Click a card value; type a valid value and press Enter. Repeat with Escape and an invalid value; confirm the old value is retained on cancellation/invalid input and the original grid remains usable. Try clicking another control instead of pressing Enter. Exercise MIDI input while the temporary editor is open; verify playing still sounds but does not redirect the editing context.
5. Right-click a knob and cancel; then try reset, min, max and copy. Change Slot/engine/page; ensure a stale popup cannot modify a different Slot. Try repeated engine variant changes while dragging.
6. Use Actions and Alt+Shift+F > More actions to copy a MIDI note's layers, select an empty destination note and paste. Verify the layer limit and delete only intended layers. Verify existing Ctrl+C/X/V workflow with MIDI keyboard editing mode still requires a played note. Use a disposable preset for destructive tests.
7. Rename from each grid; confirm/cancel and check focus. Open/cancel the preset browser, save and file chooser; test switching to another REAPER window while a menu is open. Escape in the ordinary grids must retain REAPER's FX-window behavior.

## Verification

Four existing integration scripts and the new TEST40.3 source-level integration script were run locally. Four independent C++ unit tests (incremental search, keyboard theme, MIDI router, Slot geometry) were compiled and executed locally. Full CMake configuration failed before compilation because this environment could not resolve github.com to download JUCE 8.0.15. Windows VST3 compilation, interactive mouse behavior and NVDA focus/announcement tests are not verified; run the GitHub Actions build and the checklist above.
