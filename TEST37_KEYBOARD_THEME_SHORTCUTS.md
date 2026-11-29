# LR-608 0.99.34 TEST37 – Keyboard theme and customizable shortcuts

Based on TEST36.3. No DSP, preset serialization, parameter IDs, engine catalogue or VST3 identifiers changed.

- 90 playable engines, independent Sound/FX theme per engine, plus Global (181 preferences). Off has no grid. Slot grid stays Standard.
- Ctrl+Alt+K in the engine parameter grid or Value toggles the theme and preserves the selected parameter. Keyboard is announced when entering an active grid. Direct keys and blocks are derived from the validated LB-303 implementation.
- Edit Shortcuts follows engine Value/numeric edit by Tab; no fixed accelerator. 43 main-window assignments, including separate copy/cut/paste aliases, Sound/FX, Global, Slot report, rename, audition, and reset. Native dialog and text editing keys remain fixed. The existing Alt++/numpad aliases refer to the same preset command.
- The settings file persists the exact assigned chord or Disabled; a reassigned or disabled original chord cannot trigger its old main action. The current preset and project are not changed by preferences.
- Updated built-in help in eight languages and About. Release version remains 0.99.34 pending runtime validation.

## Windows manual acceptance checks

1. Enter engine Sound grid, toggle Keyboard, use 36 direct keys and Alt+Up/Down, change value/Step and test silent boundaries. Toggle back to Standard and check unchanged search.
2. Select another engine, return to the first, change FX and return to Sound; test Global separately. Reopen plugin to check persistence; load another kit and verify themes are not part of it.
3. Open Edit Shortcuts by Tab after Value or numeric edit. Check arrows, Home/End, Enter, Delete, Alt+S, conflict feedback, Cancel, OK and focus return. Assign a new Sound/FX shortcut; original must no longer change pages. Disable Alt+V and confirm live hints and direct shortcut are removed. Restore defaults.
4. Check Ctrl+Shift+A in both grids and both Value controls with REAPER/NVDA, including reassignment. Test slot audition, MIDI layer operations, preset browser and Esc routing. Perform destructive shortcut tests only on a disposable kit.

Native Windows compilation and REAPER/NVDA testing are not performed in the source-preparation environment.
