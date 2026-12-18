# What does skipping silent voices save?

## Context

2026-12-18 · host / synthetic, shared `FingerVoices` mixer, no artwork model or device needed. [Protocol and criteria](https://github.com/ScivizLabVienna/QuestAi/issues/3): bit-identical samples, at least 10% lower median time at rest and for one voice, at most 5% regression with ten. Compare [a8c0869](https://github.com/ScivizLabVienna/QuestAi/commit/a8c08698bf655b0a990145c91761851a39c57c19) with [3835fc3](https://github.com/ScivizLabVienna/QuestAi/commit/3835fc3247d89c8b144b3eeff652d8be4b61c647) on `perf/idle-finger-voices`. Only change: each block, find the first and last voices with nonzero targets **or** nonzero envelopes. Keep interior silence checks, oscillator phase rules and summation order. No allocation.

## Reproduction

Run in a fresh checkout of the candidate. GCC 13.3.0, x86-64 WSL2, one logical CPU. Adapt CPU 2 to the host. Do not define `NDEBUG`.

```sh
make test hands
LIBGL_ALWAYS_SOFTWARE=1 make render
mkdir -p build/before
git archive a8c08698bf655b0a990145c91761851a39c57c19:android/app/src/main/cpp voices.h | tar -xf - -C build/before
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -Ibuild -Iandroid/app/src/main/cpp tests/voice_bench.cpp -o build/voice_ab
taskset -c 2 build/voice_ab
```

## Functional observations

The reference and candidate returned bit-identical results on **1,248,000 samples**: 1,300 blocks of 240 at each of 8, 44.1, 48 and 96 kHz. Includes all 1,024 masks per rate, invalid targets, changing pitch, releases and re-attacks. A separate block-by-block release test covers the outer digits of each hand. The host checks, both software renders and ASan/UBSan on `voice_check` passed. No device I/O, audio files or listening test.

## Measurements

Nanoseconds per sample, including `prepare` once per 240 samples, `mix` and checksum accumulation. Precomputed pitch and carrier; excludes synthesis of the carrier, hardware, scheduling deadlines and AAudio. Each 48 kHz trial represents five seconds of audio. One warm-up per mixer per mask, then 21 alternating-order pairs, no exclusions. `steady_clock` elapsed time divided by samples in the trial. Nearest-rank p50 and p95 **across trial averages**, not per-sample tails. Percent change is the ratio of medians minus one. First A/B run below; final column gives both repeat runs. An A/A control before editing gave median differences from -0.5% to +1.2%.

| Nonzero targets | Baseline p50 / p95 | Candidate p50 / p95 | p50 change | Repeats |
|---|---:|---:|---:|---:|
| None | 8.948 / 11.776 | 0.969 / 1.084 | -89.2% | -89.0%, -89.0% |
| Left thumb | 24.209 / 24.524 | 11.983 / 12.327 | -50.5% | -47.6%, -47.5% |
| Right little | 13.485 / 27.320 | 6.221 / 16.145 | -53.9% | -53.8%, -53.7% |
| Left five | 27.939 / 37.560 | 25.206 / 32.155 | -9.8% | -7.4%, -7.3% |
| Right five | 28.882 / 53.900 | 25.002 / 33.411 | -13.4% | -13.3%, -13.8% |
| All ten | 47.494 / 49.206 | 47.465 / 48.095 | -0.1% | +0.4%, -2.1% |

## Decision and limitation

Keep for review for **exact silence and sparse inputs**. Absolute timings varied, particularly for the first left-thumb trial set. The last all-ten repeat had a worse p95 (86.938 to 92.533 ns/sample); there is no reliable full-mix speedup. Timing is not a CI assertion.

**Negative integration result:** a separate host probe sampled the `modal_fingers` test double in `tests/gl_check.cpp` after `art_update` with valid head only, then 72 frames of `performance_pose(k/72.f)`, then 1,080 frames head only at 72 simulated samples/s. Both styles started at 0/10 nonzero, rose to 10/10 and retained 10/10 tiny positive targets after 15 seconds of rest (peak 4.2038954e-45, subnormal). These are not evidence of audible tones. This branch does not change the renderer's decay, so the exact-silence speedup **does not apply to that post-play interval**. Floating-point handling may differ on ARM.

Rollback to `a8c0869` for the unmodified mixer. Next experiment: separately test settling a released accent to exact zero below a declared floor, checking voice release and re-entry. No APK executed; display, battery, thermal, device audio timing, physical gestures and wearer comfort remain unmeasured. Build evidence belongs in [#3](https://github.com/ScivizLabVienna/QuestAi/issues/3).
