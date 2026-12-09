# LR-608 0.99.36 TEST40.2 — Sound/Layer files, reset, browser and zoom

Based on TEST40.1, with the original Lr68 VST3 identifier and GitHub workflow. The contributed Level/Volume range and the DSP are unchanged from TEST40.1.

## Commands

Alt+Shift+F opens Sound and Layer Files (unless an existing custom binding already uses this chord; in that case assign the new menu in Edit Shortcuts). Menu items: Save Sound to File, Load Sound from File, Save Layer to File, Load Layer from File, Reset Sound to Loaded Preset, Copy Parameter Value, and Zoom submenu. The six individual sound/layer/reset/copy commands initially have no shortcut. All seven new command IDs are in Edit Shortcuts with independent keyboard and MIDI assignments; existing assignments are retained. The toolbar has mouse buttons for files and reset. The original context menu on knob cards is retained.

- .LR608Sound uses the contributed XML-in-text format. Loading a single sound replaces the engine, Sound/FX parameters and slot name, but keeps the destination MIDI note, output, choke and roll. A filled destination prompts for confirmation.
- .LR608Layer uses the contributed MIDI-key clipboard format. It saves all active layers of the selected slot's MIDI note. Optional name and Roll metadata is added for file exports; older donor files remain readable. Load appends layers to the chosen note, preserving output/choke and restoring Roll/name when present; no partial import when capacity is insufficient (8 per note or available slots).
- Default export folders: Documents/LR-608/Exports/Sounds and Layers. Native save/open dialogs; file extension is checked and overwrites are guarded.
- Reset Sound returns the selected physical slot's Sound/FX parameters and engine to the last successfully loaded/confirmed or saved kit. It does not change note, output, choke, roll, slot name, or other slots. A slot without an original sound reports this rather than deleting the current sound. Baseline is persisted separately in host state, and is not changed by auditioning a preset in the browser. Older host states without a baseline use their restored state as the initial baseline.

## UI

Scaled design surface: 50, 75, 100, 125% zoom, or freely resize window. Zoom is saved as a local UI preference. The visual folder tree shares the original accessible preset browser/list and does not add Tab stops. The slot and parameter grid controls and their existing accessibility handlers remain in place. The tree and zoom are adapted from the contributed branch to the TEST40.1 layout rather than replacing the original editor.

## Verification

- Four Python integration checks passed locally (Alt+D, host automation, incremental search, 51 shortcut IDs).
- Four standalone C++ tests passed locally (incremental search, Keyboard theme, MIDI router, slot grid).
- Added JUCE-dependent PresetAudit tests for sound/layer file roundtrip, baseline after cancelled preview and host reopen, routing, roll, names, invalid files, and layer capacity. Added old shortcut-config conflict migration test. These run with the existing Windows build/ctest workflow.
- Full configure/build was blocked by inability to resolve github.com when FetchContent attempted to download JUCE 8.0.15. Windows VST3 compilation, native dialogs, graphical rendering and NVDA behavior still need to be verified on GitHub Actions/REAPER. No claim of runtime verification for the new features.
