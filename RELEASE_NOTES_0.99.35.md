# LR-608 0.99.35 — Per-engine Keyboard Theme and Customizable Shortcuts

**Release date:** 29 November 2026  
**Repository:** https://github.com/Lo-lo78/LR-608

## Keyboard theme

- Ctrl+Alt+K toggles Standard and Keyboard in the engine parameter grid or Value.
- Each of the 90 playable engines remembers its Sound and FX themes independently, and Global has a separate preference (181 preferences in total). Preferences are shared across Slots using the same engine and persist across plug-in sessions.
- 36 direct parameter keys per block: 1–0, Q–P, A–L and Z–M.
- Up/Down adjusts value, Left/Right changes Step, Page Up/Down adjusts more widely, Home/End sets maximum/minimum, Alt+Up/Down moves between blocks, and Backspace resets the selected parameter.
- Silent boundaries and unused positions. The screen reader announces Keyboard on entering a grid using that theme.
- Standard navigation and incremental search remain available; the Alt+D Slot grid remains Standard.

## Edit Shortcuts

- Accessible button reached by Tab after engine Value or numeric editing, with no dedicated accelerator.
- 43 customizable main-window assignments, including Sound/FX, Global, Slot navigation, audition, MIDI layer operations, automation and preset commands.
- Accessible command list, assignment and disabling, Alt+S search by shortcut, conflict detection, individual and global reset, OK to save and Cancel to discard.
- Dynamic shortcut hints follow the effective assignments; the original shortcut no longer invokes its old action after reassignment or disabling.
- The 36 direct Keyboard keys, native editing and dialog navigation remain fixed.
- Theme and shortcut preferences are local, separate from kits and host projects, under `%APPDATA%\Lo-lo78\LR-608`.

## Accessibility and compatibility

- Includes Ctrl+Shift+A REAPER automation support from the TEST36 series: toggle the selected automatable parameter's active envelope without deleting its recorded points, with the NVDA Auto indicator.
- Updated About, README and built-in HTML Help in eight languages.
- No DSP, preset serialization, engine catalogue, VST3 identifiers or parameter IDs changed from TEST37. All 128 Slots, 90 playable engines plus Off, layering and 32 stereo output pairs are retained.

## Installation

Download the compiled Windows VST3 ZIP from GitHub Releases and extract `LR-608.vst3` to your VST3 directory. Rescan plug-ins in the host. The source archive is for development and does not contain a compiled plug-in.
