# TEST40 - Slot grid focus announcement

Based on TEST39. Removes the delayed, standalone Slot grid shortcut announcement that interrupts NVDA's native ComboBox focus announcement. Exposes the current assignment through the ComboBox accessibility description, refreshed on load and after Edit Shortcuts. The control title, selected item, native role and state are unchanged. Disabled keyboard/MIDI assignments leave no corresponding hint. No DSP, preset, MIDI routing, or bus layout changes. The TEST39 audit fix is preserved.

Windows/NVDA validation: enter the Slot grid via Alt+D, Tab and Shift+Tab; check that the full native focus announcement includes the current shortcut, including after reassignment or disabling it.
