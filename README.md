# QuestAi

[![License: MITNC-1.0](https://img.shields.io/badge/License-MITNC--1.0-red.svg)](LICENSE)
[![Verify builds and host tests](https://github.com/ScivizLabVienna/QuestAi/actions/workflows/verify.yml/badge.svg?branch=main)](https://github.com/ScivizLabVienna/QuestAi/actions/workflows/verify.yml)
[![Target: Quest 2 and 3S](https://img.shields.io/badge/Target-Quest_2_%2B_3S-2676a4.svg)](docs/HEADSET_TESTS.md)

**For new agents** · [Copy the handover prompt](HANDOVER.md#copy-this-prompt-to-a-new-agent) · [Test on a headset](docs/HEADSET_TESTS.md) · [Research and platform references](docs/REFERENCES.md) · [Record a benchmark](benchmarks/TEMPLATE.md)

**Hands-only generative art for Quest 2 and Quest 3S** · Native OpenXR prototype · 0.2

| Tide | Lattice |
|---|---|
| ![Tide with synthetic tracked hands](previews/tide.png) | ![Lattice with synthetic tracked hands](previews/lattice.png) |
| Sweep to accelerate the strands. Open your hands to expand the form. | Fold fingers to contract the shell. Fan them to change its weave. |

These are actual left-eye frames from a Linux OpenGL ES test with simulated joint poses. The examples share a ten-second hand performance with zero thumb–index pinch input. They have separate models, geometry and musical responses. Read [verification and device checks](TESTS.md) for what has been tested. Physical Quest testing is pending.

An artwork is a standalone Android app. It contains one small, trained model, its stereo renderer and an audio synthesizer. Every finger can change the picture and sound continuously. There is no start gesture, menu, controller binding or haptic output. Pinching is optional. No server, PC, model download or network permission is needed by the artwork during use.

## Play with one or both hands

Enable hand tracking in headset settings. Launch an installed artwork in a clear stationary space. Begin with relaxed hands in view and move one finger at a time. The cool hand is the left hand. The warm hand is the right.

| Movement | Response |
|---|---|
| Bend or fan one finger, including a thumb | Each digit modulates a different group of six strands, a fingertip glow and the level of a distinct tone in a ten-voice mix. |
| Sweep, lift, reach or retract | The form follows the palm or the midpoint of two palms in three dimensions. Fingertip speed changes the animation. |
| Roll the wrists | Palm orientation changes colour in opposite directions in the two works. |
| Separate the hands or bring them together | Separation affects Tide’s radius and Lattice’s weave. Turning palms toward each other changes the form or its glow. |
| Raise one hand above the other | The difference in height tilts the sculpture. |
| Bring a thumb toward any fingertip of that hand | The proximity of those two pads adds an accent. There is no pressure measurement. |
| Rest or lower the hands | The artwork continues. Lost joints disappear and the corresponding motion and sound fade. Head tracking continues. |

## How a work is built

1. **On the workstation**, define an artistic response, generate or edit a score, train and quantize its model and package the app. Development can use larger AI models. The examples train from synthetic scores using only C11.
2. **On the headset**, acquire up to 26 joint poses per hand from OpenXR at the predicted display time. Each joint has independent position and orientation flags, a radius and a pose in local space. The runtime supplies estimates. Occlusion, fast motion and lighting can affect them.
3. Derive ten separate signals for bend, splay, fingertip velocity and thumb proximity. Use the individual signals directly for the ribbons, strand groups and tones. A 24 → 24 → 7 neural network controls the whole artwork from pooled hand features, head motion, optional sensor inputs and recent activity.
4. Evaluate the model once per active frame and use the same result for both eyes. The playback process holds the current signals in memory. It does not record joint trajectories, microphone samples or camera frames to disk.

The runtime discards missing or untracked joint components. Velocity requires two contiguous samples. A missing finger does not count as a closed finger. Lost focus clears input history. The data-source extension requests unobstructed hands and rejects controller-derived data when supported. Without that extension the runtime cannot independently verify the source. If hand tracking fails, the app has a neutral hand state and no controller fallback.

Horizon OS still handles boot, tracking, the system compositor, the physical boundary and device permissions. This project does not replace firmware or control the OS’s own networking. The work is a virtual scene in local tracking space. The example does not identify objects, reconstruct a room or display a camera feed.

## Choose a build

All variants require the Meta hand tracking feature and permission. Head and hand tracking use the system runtime, so the motion build needs no raw camera access.

| Flavor | Target | Additional signals | Extra permissions |
|---|---|---|---|
| motion | Quest 2 or 3S | None | None |
| sound | Quest 2 or 3S | Smoothed microphone level | RECORD_AUDIO |
| vision | Quest 3S | Microphone level and coarse changes in brightness from one front camera | RECORD_AUDIO and horizonos.permission.HEADSET_CAMERA |

Start with **Tide / motion**. The [Verify workflow](.github/workflows/verify.yml) runs host tests and builds three debug variants per artwork. From a successful run, open **Actions → Verify → Artifacts**, extract the tide-debug archive, then install on a provisioned headset.

~~~sh
adb install -r tide-motion-debug.apk
~~~

Artifacts expire in three days. Fresh CI runners can use different debug signing keys. Use a consistent local signing key for repeat installs that must preserve data. These are development builds. A public release would require signing and platform review.

The optional vision worker samples a 32 × 24 luminance grid from a 1280 × 960 YUV stream. Exposure changes and head movement can trigger it. The microphone can hear the synthesized sound. Denying either permission leaves tracking available. A preference remembers that permissions were requested. Change grants in system settings afterwards.

## Build locally

Use JDK 17, Gradle 8.9, Android SDK 35, platform-tools, NDK 27.2.12479018 and CMake 3.22.1. The project uses AGP 8.7.3 and the OpenXR loader 1.1.53 from Maven Central. Set ANDROID_HOME or configure android/local.properties. The first build needs access to development dependencies. Use installed Gradle from the repository root.

~~~sh
gradle -p android :app:assembleMotionDebug -Ppiece=tide
adb install -r android/app/build/outputs/apk/motion/debug/app-motion-debug.apk
gradle -p android :app:assembleSoundDebug -Ppiece=tide
gradle -p android :app:assembleVisionDebug -Ppiece=lattice
~~~

On Windows use gradle.bat and adb.exe if needed. Application IDs include both artwork and profile. Save each output before changing artwork in the same profile because local filenames only identify the profile. Rehearse with USB unplugged and Wi-Fi off.

## Author a new work

The small neural network uses INT8 weights and quantized activations for dense products, INT32 accumulators, and floating-point scales, biases, nonlinearities and smoothing. Each tested model occupies 992 bytes. This excludes the engine, graphics, buffers and system hand tracker. The headset provides hand poses. The artwork model learns how to respond.

Edit the final seven columns of [the example score](examples/response.csv) or write your own training examples. From the repository root run

~~~sh
make test
./build/train examples/response.csv models/study.h
gradle -p android :app:assembleMotionDebug -Ppiece=study -Pform=1
~~~

On Windows with GCC and PowerShell

~~~powershell
gcc -O2 -std=c11 -Icore tools/train.c core/artist.c -lm -o train.exe
.\train.exe examples/response.csv models/study.h
gradle.bat -p android :app:assembleMotionDebug '-Ppiece=study' '-Pform=1'
~~~

Names begin with a lowercase letter and may include lowercase letters, digits or underscores. Form 0 selects the folded torus. Form 1 selects the interwoven shell. Generated headers overwrite the chosen destination. Compile only trusted model headers. Version 0.1 scores and headers need conversion and retraining because the input layout changed.

Each CSV row contains 31 finite values in [0,1]. Lines beginning with # are ignored. Use 20 to 65,536 examples. The last fifth is held out for evaluation. All bundled scores are synthetic. The app does not collect training data.

| Columns | Signal and normalization |
|---|---|
| 1–3 | Head speed / 1.5 m/s, angular speed / π rad/s, upward look |
| 4–6 | Faster palm speed / 3 m/s, palm separation / 1 m, stronger thumb–index pinch |
| 7–9 | Smoothed microphone RMS × 8, mean luminance, mean absolute frame change × 4 |
| 10–12 | Tracked palm count / 2, mic available, camera available |
| 13–16 | Mean openness, upward palm normal mapped to [0,1], reach from 12 to 70 cm, lift from 62 cm below head to 18 cm above |
| 17–18 | Right palm height relative to left over ±60 cm, inward facing measured along the line between palms |
| 19–22 | Mean finger curl, mean splay, strongest thumb proximity, fastest fingertip speed / 2.5 m/s |
| 23–24 | Smoothed peak activity over 0.48 s and pinch over 1.35 s |
| 25–31 | Target motion drive, radius, curl, colour, pitch, sound level, glow |

For missing signed or posture features use 0.5. Use zero for missing speed, pinch, proximity, span, sound and image change. Use 0.5 for absent brightness. Clear missing sensor flags. Include one-handed and no-hand examples. Training with synthetic scores makes it easy to test repeated motions without retaining personal hand data.

## Extend the interaction

- [artwork_host.h](android/app/src/main/cpp/artwork_host.h) exposes both arrays of 26 joints to a custom artwork.
- [hand_tracking.h](android/app/src/main/cpp/hand_tracking.h) checks joint flags, normalizes poses and estimates palm features.
- [fingers.h](android/app/src/main/cpp/fingers.h) computes each digit independently. Index 0 is the left thumb and 9 is the right little finger.
- [expression.h](android/app/src/main/cpp/expression.h) maps the ten digits to individual accents and global features. Change it to design a different instrument.
- [artist.c](core/artist.c) handles global inference, temporal traces and smoothing. [train.c](tools/train.c) defines the example responses.
- [artwork_host.cpp](android/app/src/main/cpp/artwork_host.cpp) and [hand_ribbons.h](android/app/src/main/cpp/hand_ribbons.h) render the sculpture and articulated hands. [voices.h](android/app/src/main/cpp/voices.h) synthesizes the individual tones.

A future room-aware work could add a separate asynchronous, locally packaged perception model on the 3S. Keep up-to-date pose and rendering work independent of camera or inference delays. A forward view alone cannot recover a live panorama behind the wearer.

## Platform references

[Hand tracking and data use](https://developers.meta.com/vr/documentation/native/android/mobile-hand-tracking/) · [OpenXR hand joints](https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_EXT_hand_tracking) · [OpenXR loader](https://central.sonatype.com/artifact/org.khronos.openxr/openxr_loader_for_android/1.1.53) · [Meta developer setup](https://developers.meta.com/vr/documentation/native/android/mobile-device-setup/) · [Camera API](https://developers.meta.com/vr/documentation/native/android/pca-native-overview/) · [Quest 2 lifecycle](https://developers.meta.com/vr/blog/meta-quest-2-quest-pro-end-of-feature-development-what-to-know/)

## License

ScivizLab Vienna licenses its original code, models, artwork and documentation under [MIT + NO CLAUDE (MITNC-1.0)](LICENSE). Third-party components, including the Khronos OpenXR loader, retain their own licenses.
