# LR-608 0.99.35 TEST38

- Grid focus is tracked directly, including Tab, Shift+Tab and Alt+L. Say Keyboard when the saved theme is Keyboard; no theme announcement in Standard.
- Repeated direct key queries the live parameter/value. Invalid positions and grid boundaries remain silent.
- Main Tab ring: Slot grid, parameter grid, Value, Edit Shortcuts. Slot Value is still reachable with Enter or Alt+V; numeric editing with Alt+E. Global has a Grid/Value ring. Reset, Initialize, Clear All Slots, preset buttons, Help and About are hidden; shortcuts dispatch the original actions directly. Dialogs return to their prior visible control or a safe fallback.
- Single list of 44 commands, including optional Edit Shortcuts (unassigned). NVDA current-row title follows selection and assignments. All 44 have separate persistent keyboard and MIDI bindings.
- Enter learns keyboard or MIDI; Shift+Enter MIDI only. Delete clears keyboard; Shift+Delete clears MIDI. Alt+S searches either. MIDI Mode: Trigger, Increment, Decrement, Release. Consume MIDI is off by default. MIDI learn and command execution reuse the LR-608 editor timer and the LJuno TEST146 router. The incoming MIDI path checks the router before drum timing; generated rolls and auditions are not intercepted. No SysEx, system messages, MIDI 2.0 or relative encoder protocols. Host VST3 MIDI delivery must be tested.
- Native text editing and internal dialog navigation remain fixed. MIDI commands operate only with editor open outside other dialogs; musical MIDI passes through unless Consume is enabled.
- Public version stays 0.99.35 for validation; Windows/JUCE/NVDA testing is pending.
