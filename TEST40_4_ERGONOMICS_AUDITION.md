# TEST40.4 — Original v5.5 ergonomics and audition clock gate

Base: 0.99.36 TEST40.3.2 (the working VST3). The contributed v5.5 RAR is the visual reference. The official VST3 identity, slot architecture, parameter catalog, automation, keyboard themes and shortcut/MIDI map remain unchanged.

## Visual integration

- Restore the contributed 1180 x 764 logical canvas, compact header with Initialize, Clear All Slots, zoom, Browser, Save preset, Help and About, and its original visual palette, rounded controls and typography. Retain the official LR-608 name and saved zoom; new installations default to 75%.
- Restore the four slot columns (Slot / Engine / Layer; MIDI Note / Choke; Roll per Slot; Output / Actions), with Audition and Rename directly under Output. The accessible slot selector and value are immediately below the columns, followed by Sound, FX, Global, File and Reset All Parameters. The existing extra Actions command stays on this row. The original sound/FX groups and additional official parameters remain available in the knob board.
- The bottom strip restores the current parameter, fine slider/value and Reset parameter. Edit Shortcuts is retained in the footer. Existing explicit keyboard focus order is unchanged. Restored visual buttons are mouse-only; their existing shortcut actions remain available through the official accessible command router.
- Preset browser returns to its top Back/path/Close strip and a 330 px folder tree. Opaque modal backdrop hides the dashboard while retaining the existing dialog logic and focus restoration.

## Audio processing

Audition was already a direct single-slot voice trigger at velocity 115. The old renderer still scanned all 128 timing engines on every sample, even with no held Roll, Drag or pending generated MIDI. The clock now sleeps when no timing engine needs it, wakes after incoming MIDI at the actual sample, and stops when the final timing event finishes. At every block the timing settings are still updated and the gate is checked. All voice start, routing, overlap, FX and output-stage code is unchanged. If no delay send is enabled in the block, skip scanning all delay tails per sample; enabled delays retain the existing tail path.

The new standalone regression compares the old scan loop and the gated loop using real DrumTimingEngine instances. In the 16,000-sample audition-only synthetic run, scheduler predicate calls fell from 2,064,000 to 16,000; the two direct triggers are identical. In the mixed run, all 17 collected trigger/generated MIDI events match exactly; scans fell from 2,055,888 to 1,055,193. These are isolated scheduler counts, not measured REAPER CPU or an audio null test. The regression is registered with CTest. Existing timing audit, four standalone accessibility/keyboard C++ tests and all five Python integration guards passed locally.

## Test in REAPER

1. Check Alt+D, Alt+L, Tab, Ctrl+Alt+K, Alt+Shift+F, Edit Shortcuts and Ctrl+Shift+A. Confirm the restored visual-only buttons do not become Tab stops.
2. Compare layout against the contributed v5.5 preview at 75%/100%. Verify Sound/FX/Global, browser, modal close and the retained new commands.
3. Compare Alt+T, clicking Audition and MIDI Note On at velocity 115, same single layer, same engine/settings, same transport and audio buffer. Compare RT CPU as well as FX CPU and check return to idle. Test Roll/Drag and delay tails while auditioning.

The complete Windows VST3 compilation, actual appearance and CPU measurements in REAPER have not been performed in this environment.
