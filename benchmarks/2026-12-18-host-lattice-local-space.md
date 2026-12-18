# Lattice motion: can a LOCAL origin change play a stationary hand?

## Context

**2026-12-18 · host / synthetic only.** [Protocol and decision rule](https://github.com/ScivizLabVienna/QuestAi/issues/1#issuecomment-7839279205): no excess accent or motion on the crossing sample, no lost posture, normal motion before and immediately after. One change: exclude that pair from velocity calculations. No model or filter retuning.

| Field | Record |
|---|---|
| Baseline | [main at a8c0869](https://github.com/ScivizLabVienna/QuestAi/commit/a8c08698bf655b0a990145c91761851a39c57c19) · [Verify 50280606123](https://github.com/ScivizLabVienna/QuestAi/actions/runs/50280606123) |
| Candidate | [fix/local-space-motion at 0fd2ef9](https://github.com/ScivizLabVienna/QuestAi/commit/0fd2ef914a8ec1712015325b4c9e648c331cde2e) · `make hands` uses style 1 before inference; `make render` uses `lattice.h` |
| Static package check | `org.scivizlab.artwork.plattice.motion`, baseline ARM64 debug SHA-256 `debe10ae7b9a3febc6867bfd0b0f976ed852041739a0cba014f90a0e57e8b853`. Verified signature and permission profile. No APK runs in this comparison. Candidate CI evidence tracked separately in [#1](https://github.com/ScivizLabVienna/QuestAi/issues/1). |
| Host | WSL2 x86-64, GCC 13.3.0, C++17 `-O2`, OpenXR headers 1.0.20, Mesa llvmpipe LLVM 20.1.2. Deterministic values, no wall-clock measurement or warm-up. |

## Reproduction

```sh
make test hands
LIBGL_ALWAYS_SOFTWARE=1 make render
sha256sum build/lattice.ppm
```

[Regression](https://github.com/ScivizLabVienna/QuestAi/blob/0fd2ef914a8ec1712015325b4c9e648c331cde2e/tests/recenter_check.cpp) replaces the [wearer rehearsal](../docs/HEADSET_TESTS.md#4-run-the-wearer-rehearsal) with the no-pinch fixture at 1 s. Shift all tracked positions and the head by 25 mm along X. Compare the unmarked pair (old behavior), the same pair with a LOCAL event effective at the second sample, and two identical post-shift poses (rest). Test left alone, right alone and both once at each rate; no exclusions. A separate head-only pair rotates by 0.02 rad. The unmodified two-hand baseline was also measured before the change. The new comparison failed with the old continuity condition.

## Functional observations and measurements

Accent excess is the largest difference from rest across ten raw digit controls before smoothing, **not** audio amplitude. The rates below are simulated, not display settings.

| Scenario | Unmarked | With change event |
|---|---:|---:|
| Two hands, 72 samples/s, peak excess | 0.201600 | 0 |
| Two hands, 90 samples/s, peak excess | 0.252000 | 0 |
| All hand configurations, excess digit samples / present | 40/40 | 0/40 |
| Head turn control, 72 / 90 samples/s | 0.458406 / 0.573008 | 0 / 0 |

On the marked frame all model inputs and individual accents matched rest exactly. The next translation again produced head, palm and fingertip speed. Session and space filtering, duplicate and out-of-order announcements, a skipped update, and `poseValid=false` passed. AddressSanitizer and UndefinedBehaviorSanitizer passed on the synthetic test. The standard no-event render retained 131663 / 132360 lit pixels and the same left-eye PPM SHA-256 on baseline and candidate: `11235684335327007c34c6f467a1008d2aebf12e0315d4a196f73df562c409e9`.

## Decision

Keep for review. The one pair spanning a coordinate change cannot separate real motion from the offset; its velocity contribution is deliberately lost. A late or absent runtime event cannot repair a previous accent. No claim about scene anchoring or physical latency. Headset, wearer, focus transitions on device, optional grants, sound, cold launch, frame timing, power and thermal metrics are **unmeasured**: host tests did not contact a headset.

Rollback: use the unmodified baseline above. Next, when device testing is enabled, run the baseline motion rehearsal first; then repeat a stationary recenter followed by one moving finger, comparing reported LOCAL event time, first affected sample and perceived accent separately.
