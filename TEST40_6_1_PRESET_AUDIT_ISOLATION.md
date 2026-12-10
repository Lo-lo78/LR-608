# TEST40.6.1 — isolate external browser audit

GitHub Actions for TEST40.6 built the VST3 successfully; 11 of 12 CTest cases passed. LR608PresetAudit failed at HiHat bank retention. The newly inserted external-browser fixture had previewed, committed and restored a complete state on the same processor subsequently used for legacy engine-bank checks. Complete-state restore resets legacy bank caches, so this is not an isolated fixture.

The new test uses its own processor and temporary library/external folders. It checks filtering, external preview cancellation (including edited Kick Level and preset path), external commit, and unchanged library enumeration. It cleans up the workspace. All original bank assertions remain untouched. No production DSP, preset manager, menu behavior or accessibility code has changed; only the About test label has changed.

All seven source guards run locally. JUCE is not available locally (GitHub DNS failure), so CTest and the new runtime fixture must be verified by GitHub Actions.
