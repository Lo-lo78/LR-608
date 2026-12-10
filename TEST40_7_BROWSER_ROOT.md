# TEST40.7 — Preset browser library root

- Backspace, Left and the mouse Back button stop at the LR-608 root; the keyboard boundary is silent. Returning from a child selects the folder just left.
- Old remembered external paths or drive lists fall back to LR-608. Internal remembered paths still work.
- Both the visual list and accessibility row use Folder instead of Category. Existing row numbering and extension-free preset names are preserved. The folder tree appearance is unchanged.
- The directory listing API is restricted to the library. Direct preset loading/preview APIs remain unchanged (including compatibility with prior saved references); no external navigation is exposed by the browser.
- The isolated preset audit checks external directory listing rejection and keeps the existing direct preview/commit lifecycle checks.
- No changes to accessible menus, Tab navigation, DSP or shortcut configuration.
