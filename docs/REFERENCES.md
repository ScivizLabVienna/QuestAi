# QuestAi · Research and technical references

[Handover](../HANDOVER.md) · [Device protocol](HEADSET_TESTS.md) · [Version 0.2 measurements](../TESTS.md)

Reviewed 18 December 2026. Research results below belong to their authors and experimental setups. Only the local tests and device reports in this repository establish QuestAi behavior. The candidate experiments at the end have not been implemented.

## Where the original ideas fit

| Source | What the source actually demonstrates | Direction for QuestAi |
|---|---|---|
| [llm.asm](https://github.com/alesha-pro/llm.asm/tree/3aa1d9f97824f953baee71ab0382a45f6e2260a0) | The project describes a UEFI, x86-64 and NVIDIA Ampere stack built around a specific model and machine. | Borrow specialization and a short path from launch to inference. Quest uses ARM64, platform XR services and a different GPU. Keep Horizon OS responsible for boot and tracking. |
| [DinoVision](https://github.com/kvark/dinovision/tree/dc35cdf1c7c910cdd93c5b5362846842ae469a21) | A native Quest feature-to-image pipeline with a frozen DINOv3 encoder, an RGB decoder and asynchronous inference. | Study its benchmark design, explicit data copies and GPU contention. A small scene cue may be sufficient for the artwork. |
| [360°-JEPA](https://huggingface.co/papers/2612.22573) | Matches representations along corresponding rays under rotations of a full panorama. | Explore a panoramic teacher during development when a licensed 360° source is available. The same geometry cannot be assumed for a moving perspective camera. |
| [geohot0199/JEPA](https://github.com/geohot0199/JEPA/tree/230164e8725fc4ad69ec44d511f30221e6e94045) | This link describes **INTACT**, a goal-conditioned robot control project. See the [upstream implementation](https://github.com/zju3dv/INTACT-JEPA/tree/f0907464299f29a19844fdcae835f8a47749e5d9) and [paper](https://arxiv.org/abs/2607.26056). | Train an artwork to produce bounded controls directly from recent movement. Robot control scores cannot establish whether a visitor finds the response expressive. |

### Interpreting 360°-JEPA

Zhang et al., [360°-JEPA — Latent Prediction Is All You Need](https://arxiv.org/html/2612.22573v2) · [Project](https://deepcybo-physai.github.io/360-JEPA/) · [Code at review](https://github.com/DeepCybo-PhysAI/360-JEPA/tree/ee7dda0915c886c195d623b5dde6b5772571335d) · [Weights](https://huggingface.co/Sofilyzia/360-JEPA)

The paper adapts existing visual encoders. Its released ViT-L/16 checkpoints include DINOv3-L with prototype targets (P), DINOv3-L with continuous targets (C) and MTPano-140k with continuous targets. Training uses a teacher and a predictor. Deployment retains the student encoder. The training code, chosen checkpoint and downstream evaluation head all matter.

- Table 2 reports rotated segmentation mIoU rising from 46.08 to 51.54 with P and depth δ1 from 67.25% to 78.19% with C. These are different variants and downstream tasks.
- The paper reports roughly 50.53 ms median BF16 forward time for an adapted ViT-L at batch one on an A100. Unchanged deployment cost means comparable cost to the starting encoder. It gives no Quest INT8 timing or guarantee about a headset’s frame budget.
- To reproduce the paper, keep the same panoramas, rotations, probes, encoder and evaluation splits. To build a headset work, ask a smaller question. For example, can a compact student keep one colour response stable under tilt? Report it as a different experiment.

### Interpreting DinoVision

Read [the audited report](https://github.com/kvark/dinovision/blob/dc35cdf1c7c910cdd93c5b5362846842ae469a21/REPORT.md), [protocols](https://github.com/kvark/dinovision/blob/dc35cdf1c7c910cdd93c5b5362846842ae469a21/experiments/README.md) and [model card](https://huggingface.co/mad-bot/dinovision) together. The authors describe 224 × 224 RGB input, the first three layers of DINOv3 ViT-S/16 and a learned RGB decoder. Their implementation uses Meganeura and Blade with Vulkan. QuestAi currently uses OpenGL ES.

In the reported two-chunk configuration, the application submitted 12.87 frames/s and the median inference worker time was 119.25 ms. These are separate measures. Neither is display refresh or capture-to-photon latency. A second thread may still contend with rendering for GPU time. Start with one low-rate worker, one latest-result slot and an age check. Benchmark the combined scene before selecting an inference backend. Check encoder and decoder terms separately before using any weights.

## Hands, temporal signals and evaluation

| Source | Question it helps answer |
|---|---|
| Abdlkarim et al., [Quest 2 hand-tracking accuracy framework](https://link.springer.com/article/10.3758/s13428-022-02051-8) | How can a target grid, joint-angle references and controlled timing separate spatial error from delay? Their historical Quest 2 measurements belong to their apparatus and firmware. |
| Borzelli et al., [Quest 2 hand kinematics](https://pubmed.ncbi.nlm.nih.gov/40087370/) | How do errors differ between axes and movement types? Test lateral, vertical and depth motion separately before tuning velocity or acceleration. |
| Godden, Steedman and Pan, [robotic characterization of Quest Pro and Quest 3](https://pubmed.ncbi.nlm.nih.gov/40053653/) | How can a repeatable trajectory separate jitter, accuracy and delay? Transfer the method. Test the 3S independently. |
| Casiez, Roussel and Vogel, [1€ Filter](https://gery.casiez.net/1euro/) | Can a speed-adaptive cutoff reduce resting jitter without hiding quick accents? Tune still movement first and fast movement second. Measure delay as well as smoothness. |
| Abdelfattah and Alahi, [S-JEPA](https://www.ecva.net/papers/eccv_2024/papers_ECCV/papers/04755.pdf) | Can masked skeleton training make an expressive control robust to missing joints? Use synthetic masks. Always preserve the distinction between estimated controls and tracked positions. |
| Singh and Singh, [Path-JEPA](https://singh17ashu.github.io/Path-JEPA/) | Which properties of a path survive when two gestures end in the same pose? Test simple signed swept area before a full path-signature model. |
| Bai, Kolter and Koltun, [temporal convolutions and recurrent models](https://arxiv.org/abs/1803.01271) | Can a small causal temporal convolution beat today's two smoothed histories? Compare with identical inputs and bounded memory. |
| [Touch-JEPA](https://arxiv.org/abs/2610.28519) | What supervision would be needed to infer touch magnitude? This work uses tactile supervision. QuestAi exposes geometric pad proximity only. |

## Representation learning, distillation and deployment

- [I-JEPA](https://arxiv.org/abs/2301.08243) introduces prediction in representation space. Use it to distinguish predicting a latent target from reconstructing pixels.
- [V-JEPA 2](https://arxiv.org/abs/2506.09985) studies video representation learning and action-conditioned prediction. The research question here is whether recent gestures help predict the next useful artistic response. A robot planner would require separate evidence and resources.
- [DINOv3](https://arxiv.org/abs/2508.10104) is the source of the dense visual features behind the DinoVision and DINO-based 360° experiments. Compare a compact task head with the existing luminance path before introducing a large encoder.
- [Distilling the Knowledge in a Neural Network](https://arxiv.org/abs/1503.02531) provides a teacher–student training foundation. Use larger models on a development workstation and export only the validated local student.
- [Quantization and Training of Neural Networks for Efficient Integer-Arithmetic-Only Inference](https://arxiv.org/abs/1712.05877) gives a reference for quantization-aware training. The current [inference code](../core/artist.c) uses mixed arithmetic. Compare float, post-training quantized and quantization-aware versions on identical held-out sequences before changing deployment.

## Platform and tooling

| Task | Primary references and version caveats |
|---|---|
| Configure Quest | [Meta developer setup](https://developers.meta.com/vr/documentation/native/android/mobile-device-setup/) · [Android manifest](https://developers.meta.com/vr/documentation/native/android/mobile-native-manifest/) · [Quest 2 lifecycle](https://developers.meta.com/vr/blog/meta-quest-2-quest-pro-end-of-feature-development-what-to-know/). Meta identifies v213 as the last supported Quest 2 SDK. Keep a working Quest 2 test path and verify actual firmware before adopting newer APIs. |
| Select the runtime | [Meta OpenXR SDK](https://github.com/meta-quest/Meta-OpenXR-SDK) · [Khronos loader 1.1.53](https://central.sonatype.com/artifact/org.khronos.openxr/openxr_loader_for_android/1.1.53) · [matching header](https://github.com/KhronosGroup/OpenXR-SDK/blob/release-1.1.53/include/openxr/openxr.h). A host header can expose more symbols than the Android build. |
| Track hands | [Meta hand tracking, permissions and data use](https://developers.meta.com/vr/documentation/native/android/mobile-hand-tracking/) · [locate joints](https://registry.khronos.org/OpenXR/specs/1.1/man/html/xrLocateHandJointsEXT.html) · [joint location flags](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrHandJointLocationEXT.html) · [source type](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrHandTrackingDataSourceEXT.html) · [source state](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrHandTrackingDataSourceStateEXT.html). Unobstructed input identifies a source type. Check tracking flags separately for every joint. |
| Handle timing and recentering | [xrWaitFrame](https://registry.khronos.org/OpenXR/specs/1.1/man/html/xrWaitFrame.html) · [reference-space changes](https://registry.khronos.org/OpenXR/specs/1.1/man/html/XrEventDataReferenceSpaceChangePending.html) · [display refresh](https://developers.meta.com/vr/documentation/native/android/mobile-display-refresh-rate/). Keep sample age, app timing and physical latency separate. |
| Explore newer hand APIs | [Tracking frequency hint](https://developers.meta.com/vr/documentation/native/android/native-openxr-hand-tracking-frequency-hint/) · [unextrapolated poses](https://developers.meta.com/vr/documentation/native/android/native-openxr-hand-tracking-unextrapolated-poses/). The pinned 1.1.53 Khronos header lacks these two Meta declarations. Isolate an SDK experiment, enumerate runtime support and retain the existing fallback. A hint can be ignored. Capture time permits an age estimate in the appropriate clock domain. |
| Add sensor cues | [Passthrough Camera API](https://developers.meta.com/vr/documentation/native/android/pca-native-overview/) · [OpenXR Depth API](https://developers.meta.com/vr/documentation/native/android/mobile-depth/). Camera frames, depth and tracked hand poses have distinct permissions and availability. Recheck device support and terms before any new path. |
| Build and inspect | [Android Gradle Plugin 8.7](https://developer.android.com/build/releases/agp-8-7-0-release-notes) · [NDK CMake](https://developer.android.com/ndk/guides/cmake) · [apksigner](https://developer.android.com/tools/apksigner) · [apkanalyzer](https://developer.android.com/tools/apkanalyzer). Inspect the merged APK for each flavor. |
| Test and profile | [ADB](https://developer.android.com/tools/adb) · [logcat](https://developer.android.com/tools/logcat) · [dumpsys](https://developer.android.com/tools/dumpsys) · [OVR Metrics Tool](https://developers.meta.com/vr/documentation/native/android/ts-ovrmetricstool/) · [Perfetto](https://perfetto.dev/docs/quickstart/android-tracing). Use the lightest measurement that answers the question. Keep private traces local. |
| Tune audio | [AAudio](https://developer.android.com/ndk/guides/audio/aaudio/aaudio) · [Android audio latency](https://developer.android.com/ndk/guides/audio/audio-latency). Check stream configuration, routing, buffering and output latency separately from the musical envelopes. |

## Experiments to run in order

These are proposed tests, with no claimed gains. Keep the unmodified app available throughout.

### 1. Jitter versus responsiveness

Use [the simulated performance](../tests/performance.h) and add a stationary finger, a known movement onset, an abrupt release and a dropout. Compare the current implementation against one speed-adaptive filter on a single derived signal. Measure stillness variance, onset delay, peak attenuation and false accents on return. Do not mask a real tracking failure by filling in missing joints.

The current time constants are approximately 33/100 ms for visual finger accent attack/release, 125 ms for palm-driven transforms, 85 ms for most global controls, 280 ms for tint and 12/45 ms for audio voice envelopes. The hand ribbons use the current tracked positions. These are design parameters, not measured latencies. Measure the combined response before modifying more than one stage.

### 2. A gesture that cannot be identified from its final pose

Generate equal-duration clockwise and anticlockwise circles with matching start and end poses. Include reversals, stillness, translations and interrupted tracks. Define a consistent palm-relative plane, sign convention and left/right mirroring. For a first baseline compute signed area along a short trailing path. Reset on a gap or change of reference space. Let the sign change the decay of the affected strands.

Compare the existing two traces, the analytic feature and a tiny causal temporal student with the same direct finger path. Hold out entire synthetic sequences, speeds and scales. Evaluate direction errors, false activation at rest, lag, recovery, bytes and sustained frame cost. The current CSV trainer fits rows independently. A true sequence learner needs a separate training path and sequence boundaries.

### 3. One stable room cue on Quest 3S

Start with a fixed scene, controlled changes to illumination and deliberate head turns. Test whether the current motion scalar responds too strongly to exposure or self-motion. Compare a cheap normalized change metric, an available depth cue and only then a compact visual student. Feed the same bounded artistic control in each comparison.

For a panoramic teacher, align observations using calibration, pose and timestamps. Restrict supervision to visible rays with valid correspondence. Translation, occlusion and changing scenes invalidate the pure-rotation assumption. Use synthetic environments or separately licensed material. Evaluate held-out rooms and lighting. Measure task error, false reactions, stale results, CPU/GPU cost, thermal drift and the quality of the denied-permission fallback. Keep all runtime work on the headset.
