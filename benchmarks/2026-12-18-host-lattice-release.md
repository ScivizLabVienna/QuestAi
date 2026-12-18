# Lattice motion: do finger voices finish releasing?

## Context

2026-12-18 · host / synthetic only. [Decision rule](https://github.com/ScivizLabVienna/QuestAi/issues/4): preserve early decay and the other hand, reach exact zero within two simulated seconds, respond on return and leave the standard rehearsal image unchanged. Compare [a8c0869](https://github.com/ScivizLabVienna/QuestAi/commit/a8c08698bf655b0a990145c91761851a39c57c19) with [0135827](https://github.com/ScivizLabVienna/QuestAi/commit/0135827283aee0d66b59a120626df110b1eeaf84) on `fix/release-silence`. One change: if a requested accent is exactly zero, settle its smoothed value to zero below 1e-5, the existing voice release floor. Nonzero requests remain continuous. No change to mixer code or `lattice.h`.

## Reproduction

```sh
make test hands
LIBGL_ALWAYS_SOFTWARE=1 make render
```

[Host test](https://github.com/ScivizLabVienna/QuestAi/blob/0135827283aee0d66b59a120626df110b1eeaf84/tests/gl_check.cpp) uses the real renderer update and a substitute for Android audio I/O. WSL2 x86-64, GCC 13.3.0 `-O2`, Mesa llvmpipe LLVM 20.1.2. One deterministic sequence per rate; no warm-up, exclusions or wall-clock claims. Unlike the [wearer rehearsal](../docs/HEADSET_TESTS.md#4-run-the-wearer-rehearsal), hold the 1 s synthetic pose. Remove the left hand, then both, then return. Also exercise a tiny live index movement below the floor.

For `checkRestMix`, hold both hands for 1 s, head only for 15 s, then both for 1 s. The finger mixer samples gains every 240 samples at 48 kHz with 123.45 Hz fundamental and a zero carrier to isolate the fingers. The artwork's base tone is **not** supposed to stop. A paired probe used the same sequence on both revisions and compared generated floats before the master gain. No audio capture.

## Functional observations and measurements

The new release check failed before the fix. At 2 s and again at 15 s without hands, the old path retained 10/10 positive targets and the candidate 0/10. The original targets at 15 s were subnormal on this host; this does not establish an audible sound. The candidate kept the right hand active during left release and restored 10/10 positive targets on return. The standard no-dropout PPM hash was unchanged; lit pixels left / right: 131663 / 132360.

Times in seconds from removal: first frame with all targets zero and end of the last nonzero finger sample. The baseline had **no complete rest** before return. RMS is over the 48,000 return samples. Peak target on the first frame back was equal across revisions. Last column bounds the absolute difference in isolated finger output during release, not after return.

| Simulated Hz | Zero targets | Mix settled | RMS before | RMS after | First peak | Release max diff (rounded up) |
|---|---:|---:|---:|---:|---:|---:|
| 72 | 1.05556 | 1.08802 | 0.07007203 | 0.07003032 | 0.14743915 | 7.828e-6 |
| 90 | 1.06667 | 1.09408 | 0.07000971 | 0.06990942 | 0.122695900 | 8.022e-6 |

## Decision

Keep for review. On return the waveform is **not bit-identical**: the existing mixer freezes oscillator phase when silent, whereas the old residual let it advance. All 48,000 return samples differed at each rate; RMS alone cannot certify perceived equivalence. The early release and tiny positive control checks pass. No APK executed; candidate package checks tracked in [#4](https://github.com/ScivizLabVienna/QuestAi/issues/4). ARM denormal behavior, acoustic delay, clicks, comfort, CPU/GPU, heat and battery remain unmeasured. Roll back to `a8c0869` for the original behavior. Next: after the original motion baseline, compare re-entry after extended stillness at a matched volume with a wearer.
