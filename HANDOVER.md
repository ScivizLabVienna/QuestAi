# QuestAi · Agent handover

[Headset tests](docs/HEADSET_TESTS.md) · [Benchmark template](benchmarks/TEMPLATE.md) · [Papers and documentation](docs/REFERENCES.md) · [Existing results](TESTS.md)

## Copy this prompt to a new agent

```text
Take over development and hardware validation of QuestAi.
Repository https://github.com/ScivizLabVienna/QuestAi

Read AGENTS.md, HANDOVER.md, README.md, TESTS.md and docs/HEADSET_TESTS.md.
Check the current branch, recent commits, open issues, pull requests and
benchmarks before deciding what is still missing. Preserve existing work.

Build an expressive, standalone audiovisual instrument for Quest 2 and
Quest 3S. No handheld controllers or mandatory pinch. Keep every finger
available independently. Each artwork has its own locally packaged model.
All exhibition inference and generation happen on the headset. Larger AI
models may assist development only. Preserve OS tracking and boundaries.

First establish which devices and tools you actually have. With authorized
ADB access, test the unmodified Tide and Lattice motion APKs on the available
headset. Arrange for a wearer to verify the experience. Check hand tracking,
ten independent digits, missing joints, focus loss, recovery, sound and a
cold launch without network or USB. Test optional microphone input next.
Only test the camera profile on Quest 3S. Keep the two devices' results separate.

Measure before optimizing. Establish the actual refresh rate, frame timing,
stale frames, input coverage, recovery, CPU/GPU load, memory, heat and battery.
Never report an inferred or simulated value as a hardware measurement.
Use unavailable when a metric needs instrumentation or a physical reference.
Keep raw hand data, audio, imagery, device IDs and signing keys out of Git.

Use a focused branch. Change one thing, repeat the same rehearsal, compare
against baseline and preserve a rollback path. Run host tests and verify the
APK permissions. Record outcomes, including negative results, using
benchmarks/TEMPLATE.md. Link the commit, build and report when handing off.
Continue through useful authorized steps without waiting for routine choices.

If no headset is connected, run the synthetic and build checks. Improve
coverage or instrumentation and specify the remaining device experiment.
For research, start with docs/REFERENCES.md and the ranked experiments here.
Do not add cloud inference, controller fallbacks or a heavy model dependency
to make a demo pass. End with what changed, what was measured, what failed,
what remains unknown and the next reproducible step.
```

## Starting point

The owner wants the headset to behave like a dedicated artwork. A visitor should be able to lift a hand and discover the response through motion alone. A slow wrist roll, a change in finger spacing or a movement made with just one little finger should matter. The piece should also remain coherent while the visitor rests.

The original idea combined room sensing, 360° representation learning and a minimal boot-to-model system. The implementation uses one native ARM64 application per artwork on Horizon OS. The app owns the inference, graphics and sound. Horizon OS owns boot, tracking, the XR compositor, system UI, permissions and boundaries. Access is through documented APIs. A future managed launch mode is a separate deployment question. The current app does not take over boot.

**Baseline on 18 December 2026** · [Source at 232c895](https://github.com/ScivizLabVienna/QuestAi/tree/232c89558e962f9bb126e365e17515d8bd319b31) · [Successful Verify run](https://github.com/ScivizLabVienna/QuestAi/actions/runs/50277735782)

| Evidence | What it establishes |
|---|---|
| Host and simulation | Repeatable model inference, ten independent finger channels, a 52-joint synthetic performance, stereo shader readback and separate pitches. The ten-second performance has zero thumb–index pinch throughout. |
| Android build | Two works × three sensor profiles built successfully. All six ARM64 debug APKs were checked for their embedded model and sensor permissions. None requested internet access. CI archives are temporary. |
| Hardware | No physical headset session was documented at this baseline. Check newer reports before repeating a test. Startup, real tracking, latency, thermal stability, comfort and offline use on each firmware remain device questions. |
| Research | No DINO, JEPA, LLM or generative video model runs in the baseline. Its neural component maps features to seven controls. Procedural graphics and audio synthesize the experience. |

Version 0.1 used controllers and a different score layout. Start from the hands-only 0.2 baseline or a verified successor. Avoid old bundles when testing the current application.

**If you only have a workstation**, start with these Linux commands from the repository root. The [test notes](TESTS.md) and [CI workflow](.github/workflows/verify.yml) list dependencies. The first target uses a C11 and C++17 toolchain. The other targets also need the OpenXR headers, EGL, GLES3 and Mesa. The optional video export needs FFmpeg.

```sh
make test
make hands
LIBGL_ALWAYS_SOFTWARE=1 make render
# Optional ten-second videos under build/
PREVIEW_VIDEO=1 LIBGL_ALWAYS_SOFTWARE=1 make render
```

## Operating constraints

| Decision | Consequence for development |
|---|---|
| Both headsets must be useful | Motion and sound are the common path. Quest 2 needs no app-level camera feed. Keep Quest 3S vision and future depth integrations optional. |
| Hands are the instrument | No trigger, haptic or required start gesture. Preserve independent left and right fingers, one-hand operation, and useful motion with a missing palm or fingertip. A proximity estimate cannot measure pressure. |
| Each work has its own model | Keep the trained response and assets packaged with the build. A new sensor channel needs an availability convention, tests, a matching trainer and regenerated weights. |
| Self-contained exhibition | Development may use workstations, CI, larger teachers and training tools. During playback no external app, model server, projector PC, wireless stream or internet connection is required. |
| Local sensing with minimal retention | Keep only short-lived signals needed for interaction. Use synthetic or separately licensed training data. Preserve permission denial and focus-loss behavior. Review platform data terms before changing collection. |
| Future room installations | External cameras, spatial displays, projectors and synchronized installations are a separate research direction. Protect the standalone headset path. Never imply that a forward camera observes the rear hemisphere. |

## Trace a frame through the implementation

| Stage | Files and behavior |
|---|---|
| Package | [Gradle](android/app/build.gradle) selects an artwork, form and sensor flavor. [CMake](android/app/CMakeLists.txt) compiles its generated header into the shared library. [ArtActivity](android/app/src/main/java/org/scivizlab/artwork/ArtActivity.java) handles optional grants. |
| Pose | [main.cpp](android/app/src/main/cpp/main.cpp) handles Android lifecycle and OpenXR. It requests hand trackers independently, locates both at predicted display time in LOCAL space and updates the work once per active frame, then draws both eyes. Check the focus gate first if the scene stays idle. |
| Joint validity | [hand_tracking.h](android/app/src/main/cpp/hand_tracking.h) decodes 26 joint slots per hand. Position and orientation are independently tracked. [artwork_host.h](android/app/src/main/cpp/artwork_host.h) exposes both arrays. A validity flag is essential even when a coordinate happens to be zero. |
| Finger articulation | [fingers.h](android/app/src/main/cpp/fingers.h) derives curl, splay, velocity and thumb proximity. Indices 0–4 are the left thumb through little finger, 5–9 the right. [expression.h](android/app/src/main/cpp/expression.h) computes ten independent accents and pooled features. |
| Model | [artist.c](core/artist.c) combines 22 current inputs and two smoothed histories. A 24 → 24 → 7 model outputs drive, radius, curl, tint, pitch, level and glow. The 992 bytes measured per model exclude the renderer, OS tracking and buffers. Weights are INT8. Accumulators are INT32. Scaling, nonlinearities and smoothing use floats. |
| Visual and sonic feedback | [artwork_host.cpp](android/app/src/main/cpp/artwork_host.cpp) maps each digit to six strands. [hand_ribbons.h](android/app/src/main/cpp/hand_ribbons.h) draws valid joints. [voices.h](android/app/src/main/cpp/voices.h) mixes ten pitches. [modal.cpp](android/app/src/main/cpp/modal.cpp) owns the audio and optional camera workers. |
| Training and regression | [train.c](tools/train.c) produces the two headers from synthetic mappings or a [31-column score](examples/response.csv). [performance.h](tests/performance.h) generates a deterministic rehearsal. [README](README.md) specifies units, training and custom artwork builds. |

The network sees pooled hand features. Finger identity reaches the renderer and synthesizer through the ten direct channels. An experiment that averages those channels together loses part of the instrument even if its model error improves.

## Development priorities

These are proposed experiments. Use fresh hardware evidence to adjust their order.

1. **Establish the baseline.** Install both motion artworks, confirm a wearer can play each with no pinch and no controllers, then repeat untethered. Resolve any launch or tracking blocker before changing the model. Record separate Quest 2 and 3S reports.
2. **Make failures observable.** In a debug build, accumulate low-rate summaries for active session time, hand tracker creation, source rejection, joint validity, sample gaps, optional sensor availability, skipped frames and timing. Measure the overhead of the counters. Current error logs alone cannot establish successful tracking.
3. **Improve articulation.** Rehearse lateral, vertical and depth motion, still hands, overlapping fingers, cross-hand occlusion, rapid releases and recentering. Compare the current filters with a speed-adaptive alternative. Test whether reference-space changes create false motion before adding a history reset. Preserve immediate finger feedback.
4. **Give the work short-term musical memory.** Compare a causal history model against the existing traces and a simple trajectory feature on held-out synthetic motions. Keep the direct ten-channel path. Start with one visible effect, such as a different decay for clockwise and anticlockwise circles. See [the experiment designs](docs/REFERENCES.md#experiments-to-run-in-order).
5. **Add one room cue on Quest 3S.** Test confidence-weighted near-surface response or stable illumination before attempting scene understanding. Run any added encoder asynchronously. Timestamp results, reject old work, handle denial and quantify the effect on display timing and heat. Keep a complete motion-only artwork.
6. **Evaluate custom worlds only after the above.** A teacher can help train an artwork-specific student off-device. Compare with cheaper authored controls. Keep the improvement only if the physical experience justifies the sustained resource cost.

## Coordination and handback

- Read current [issues](https://github.com/ScivizLabVienna/QuestAi/issues), [pull requests](https://github.com/ScivizLabVienna/QuestAi/pulls) and the [benchmark directory](benchmarks). Check for changes from another agent before and after the test. Use one branch per hypothesis, for example `device/q2-motion-baseline` or `research/gesture-history`.
- A hardware agent can own device evidence and profiling while a research agent owns synthetic experiments. Agree on feature order and units before editing shared headers. Compare runs at the same commit when attributing a device difference.
- Keep generated model headers paired with the exact trainer and score. Do not mix unrelated graphics, tracking and model changes in a performance comparison. Preserve the last working build. Never force-push over parallel work.
- Record the tested SHA, build variant, hardware, evidence class, comparison, limitations and next command. Use [the benchmark template](benchmarks/TEMPLATE.md) for results. If a hardware assertion cannot be checked, say what would be needed. Keep unsuccessful tests visible.
