# LR-608 0.99.35 TEST39

Windows TEST38 built all targets successfully; CTest passed 10 of 11 tests. LR608PresetAudit crashed (SEGFAULT).

The audit still allocated six 30-channel audio buffers even though the processor enables 32 stereo output buses (64 channels). The production renderer uses the enabled bus layout, so these buffers could cause out-of-bounds channel access. Each of the seven audio buffers in the audit now derives its channel count from its own processor's getTotalNumOutputChannels(). No audit assertions have been removed, no tests disabled, and no production code changed. The precise crash location is not present in the CI log; the Windows audit must be rerun to confirm the correction.
