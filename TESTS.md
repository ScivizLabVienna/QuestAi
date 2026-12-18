# Verification record for QuestAi 0.2

The following measurements come from a Linux x86-64 development host with GCC, G++ and Mesa llvmpipe. The poses and training scores are synthetic. No headset performance, physical accuracy or user comfort can be inferred from these numbers.

## Repeat the included tests

| Command | Coverage |
|---|---|
| make test | Both INT8 models, CSV retraining, individual digits, speed limits, tracking gaps, palm transforms and ten musical voices |
| make hands | OpenXR sample decoder, tracked and invalid poses, quaternion normalization, pinch, palm and extension features. Synthetic LOCAL origin changes check for false head, palm and fingertip motion at 72 and 90 simulated samples/s. |
| make render | Compiles GLES shaders, checks distinct stereo frames, checks every digit changes pixels and verifies missing hands clear. Saves left-eye PPMs under build/ |
| PREVIEW_VIDEO=1 make render | Also produces two 10-second MP4s using the same ten-finger motion with a center view and synthesized sound. Requires ffmpeg with libx264 and about 1 GB of temporary space |
| make demos | Regenerates both tracked model headers from their synthetic targets |

Use C11, C++17 and Make. The last three graphics and OpenXR checks use OpenXR headers, EGL, GLES3 and Mesa surfaceless support as appropriate. The synthetic performance in tests/performance.h passes through the runtime decoder. The audio in the video uses the same finger oscillator with a simulated output stream and boosted preview volume.

## Local results

- Each model replayed 20,000 simulated frames twice with identical output and bounded controls.
- Without pinching, increasing openness changed Tide radius by +0.332 and increasing finger bend changed Lattice radius by −0.376 on normalized scales.
- Mean absolute error across seven normalized targets was 0.005706 for Tide and 0.005038 for Lattice. Each trained on 3,277 rows and held out 819. The example CSV gave 0.008468 with 96 training rows and 24 held out.
- Each digit independently passed curl, spread, thumb proximity, missing sample and speed checks. Ten separate tone frequencies were tested and the mix stayed bounded at four sample rates.
- Both pieces passed stereo readback at 960 × 720 per eye. Each of the ten finger accents independently changed a rendered hand. Missing hands produced a blank hand pass.
- Additional development tests used temporary Android, OpenXR and audio test doubles. Eight simulated sessions exercised missing extensions, partial tracker availability, invalid joints, focus changes, both hand arrays and cleanup. All five successfully created trackers were destroyed. Mock audio and camera tests covered all four microphone/camera compile flag combinations. These mocks are separate from the included tests.

## Physical headset checklist

1. Confirm a successful Android build. Use aapt dump badging on the final APK and pipe the result to sh tests/check_permissions.sh motion, sound or vision. Confirm hand tracking is required and internet access is absent.
2. On Quest 2 and 3S, enable hand tracking and use the motion build first. Put controllers away. Launch with one hand and check both hands separately. Curl each digit, fan the fingers, turn the palms, move the hands closer, spread them and lift one above the other. Try a full session without a pinch.
3. Cover one fingertip, overlap the hands and lower them out of view. Check for false curls, unstable near-contact, sound spikes, visibility through occluders and jumps on reacquisition. Tune the artistic thresholds after checking small and large hands.
4. Test head tracking loss, focus loss, removal, pause, resume, recentering and shutdown. Confirm no stale finger sounds or poses survive a change of focus. Check latency and articulation at slow and fast speeds under exhibition lighting.
5. On sensor-enabled variants, test permission denial and later changes. Check for acoustic feedback and exposure-driven camera responses. Verify the 3S camera format on actual firmware.
6. Rehearse with USB and Wi-Fi disconnected, then test reboot. Keep system boundaries active and test stationary in a clear area. Measure frame times, dropped frames, end-to-end delay, memory, battery and thermal throttling across a full exhibition cycle.
