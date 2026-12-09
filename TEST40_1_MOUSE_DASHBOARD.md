# LR-608 0.99.36 TEST40.1 — mouse dashboard and level curve

Base: official 0.99.36. UI contribution: `lr-608.rar`, version 5.5.0.

- Ported MouseUI.cpp/h with the original rotary look, live values, typed values, double-click reset, right-click reset/min/max/copy and scrollable grouped cards.
- Visual grouping from the contributed GeneratedPages is isolated in MousePageLayout.h. The official GeneratedPages, catalog IDs, accessible order and all existing keyboard/MIDI shortcut handlers are retained. The official engine-specific contextual labels override generic labels when necessary.
- Visual Sound/FX/Global controls share the existing APVTS proxy, selected slot, capture functions, and host gestures. Mouse-only buttons and dashboard do not add Tab stops. Existing actions are available from the toolbar or Actions menu.
- The window is resizable with a responsive layout; the exact donor whole-window zoom, folder tree, extra file operations and preset-baseline reset are deferred to the next integration passes.
- The contributed `setSkewForCentre` range for unipolar Level/Volume parameters is used in the actual APVTS (20% range at normalized 0.5). Master Volume in dB, bipolar controls and Depth are unchanged. Normalized automation written before this test can change meaning; accepted for this integration. All parameter IDs remain unchanged and host automation remains enabled.
- CMake includes the new UI files. VST3 identity, version number, factory presets, DSP, processor, GitHub workflow and official keyboard catalogs are unchanged.

## Validation
Original Python integration checks passed locally. Full build unavailable here: CMake cannot resolve github.com to fetch JUCE 8.0.15. The existing CI PresetAudit now also verifies the real Level curve and automatable flags. Test on Windows with REAPER and NVDA before release.

## Manual test
1. Open a kit, use Alt+D/Alt+L, Tab, Ctrl+Alt+K, Edit Shortcuts and Ctrl+Shift+A. Check original announcements and silent borders.
2. Select a different Slot/Engine, toggle Sound/FX/Global, verify all rotary labels and values follow the same accessible list. Off must show no stale knobs.
3. Drag a Level knob, type a value, double-click reset, check right-click min/max/copy, switch Slots and return. Confirm the value persists only in the edited Slot.
4. Change Level by keyboard and host automation, ensure the mouse readout follows and the DAW automation envelope works. At the normalized midpoint, Kick Level should read 6 (range 0–30).
5. Open/close preset browser, save dialog, About and Edit Shortcuts. The mouse board must not be usable behind a dialog. Confirm normal focus restoration.
6. Resize the editor; verify the cards scroll and all original controls remain usable.
