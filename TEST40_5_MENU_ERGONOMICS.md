# TEST40.5 — menu ergonomics and shortcut files

Based on TEST40.4. No changes to the processor, DSP, parameter catalog, preset file formats, or plugin identity. Retains the Audition scheduler optimisation.

## Visual layout
- Individual bright amber captions above the nine slot selectors and Output. The redundant visual summary row is removed; its original native accessible ComboBox remains visible to the component hierarchy, focusable and transparent with mouse hit testing disabled.
- Value is immediately left of Actions. Actions uses a more visible accent. Reset Sounds invokes the existing **single selected sound** reset to the preset baseline. Save Preset uses the requested capitalization. The bottom status row is shorter. Initial zoom remains 75% if there is no saved zoom preference.
- No separate Edit Shortcuts or About buttons. The main Tab cycle is Slot grid, parameter grid, parameter Value, returning to the Slot grid (Slot Value still available via Enter/Alt+V).

## Menus
- Alt+Shift+F: File, with Sound/Layer save/load, Edit Shortcuts, Save/Load/Disable/Enable/Clear/Reset All Shortcuts and Zoom. Alt+Shift+F is always available on the main surface, even when the configurable assignment is removed or changed. It cannot be assigned to another command. Any old conflicting assignment to this reserved chord is cleared on import. File is also available on Global; sound/layer actions are disabled there.
- Alt+Shift+A: Actions, with the original kit and MIDI/layer commands plus Reset Sound to Loaded Preset, Copy Parameter Value and Edit Shortcuts only. Actions is also available on Global; slot-specific commands are disabled there. Actions has a new stable configurable ID and MIDI Learn assignment (52 total IDs); migration preserves other existing custom chords, except the reserved File chord.
- Alt+H: Help, eight languages and About after a separator. Alt+A still opens About directly with the default assignments.
- The menus use JUCE native PopupMenu navigation. Actual focus/speech and boundary behaviour should be tested in REAPER with NVDA.

## Shortcut settings
- XML export/import in Documents/LR-608/Shortcuts. Files contain keyboard and MIDI assignments plus the global enabled state. Invalid import is rejected. File menu applies settings immediately; Clear/Reset require confirmation.
- Disable/Enable is reversible; Clear removes keyboard and MIDI assignments; Reset restores the default keyboard mapping, enables shortcuts and clears MIDI assignments. Core navigation and the reserved File chord are unaffected.
- In Edit Shortcuts, changes apply only on OK; Cancel/Escape discards pending changes. Save exports the pending snapshot without applying it. Load replaces the pending snapshot. The new buttons are part of the panel's keyboard cycle.

## Checks
All six Python integration guards passed. Six portable C++ tests passed (incremental search, keyboard theme, Slot navigation, MIDI router, timing audit, Audition clock gating). ShortcutSettingsTests.cpp now includes persistence, disabled state, clear/reset, recovery migration and invalid XML cases, but requires JUCE and has not run in this environment. Full build unavailable: GitHub JUCE fetch cannot resolve the host. Windows VST3 compilation, visual appearance, NVDA focus/announcements with the transparent grid and native menu navigation remain unverified.

Suggested REAPER tests: Alt+D/NVDA+Up, Tab/Shift+Tab, Enter/Alt+V, Alt+L, all menu chords, submenu arrows and Escape, closing Edit Shortcuts from both menus, save/load round trip, Disable/Enable/Clear/Reset recovery, MIDI Learn when shortcuts are disabled, and default 75% zoom with no saved preference.
