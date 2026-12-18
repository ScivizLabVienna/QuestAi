# QuestAi hardware runbook

[Handover](../HANDOVER.md) · [Blank report](../benchmarks/TEMPLATE.md) · [Platform references](REFERENCES.md#platform-and-tooling)

**First question** — Can a wearer launch Tide and Lattice untethered, raise either hand, play each finger without pinching and recover from occlusion? Resolve that before timing a new model.

A GitHub connection provides source access. Physical testing additionally needs an authorized development machine connected to the headset and a wearer for the visual and interaction checks. If you have only a CI runner, finish the host and package checks and mark headset checks untested.

## 1. Identify the exact test

Start at the repository root. Read the current working tree before changing branches. Record the **GitHub revision of the APK** separately from the documentation revision. A CI artifact can come from an older checkout.

```sh
git status --short --branch
git rev-parse HEAD
git log -3 --oneline
adb version
adb devices -l
```

Use a configured Quest with Developer Mode and hand tracking enabled. Connect by USB data cable. Have the owner authorize the host on the headset when prompted. Select the intended device explicitly, even if only one appears. If it is offline or unauthorized, resolve that state before installing. Leave serial numbers and account identifiers out of reports.

The following commands use **PowerShell**. Replace the placeholder with the selected serial locally. Bash users can set the same variable with `QuestSerial='...'` and use the same adb commands.

```powershell
$QuestSerial = 'REPLACE_WITH_AUTHORIZED_SERIAL'
adb -s "$QuestSerial" get-state
adb -s "$QuestSerial" shell getprop ro.product.model
adb -s "$QuestSerial" shell getprop ro.build.version.sdk
adb -s "$QuestSerial" shell getprop ro.product.cpu.abi
adb -s "$QuestSerial" shell pm list packages org.scivizlab.artwork
```

Confirm `device`, a compatible headset, Android API level at least 32 and ARM64 support. Record the Horizon OS version shown in the headset settings as well. Android API level and Horizon OS version are different identifiers. Note any already-installed builds before replacing one.

## 2. Obtain two motion APKs

### From CI

Choose a successful run under [Actions → Verify](https://github.com/ScivizLabVienna/QuestAi/actions/workflows/verify.yml). Record the commit and download both **tide-debug** and **lattice-debug** archives from the same run. Extract the two motion APKs into one working directory. CI retains artifacts for three days. If they expired, run Verify on the intended branch or build the exact revision locally.

If the owner provides the original QuestAi-0.2-APKs.zip, use [the six baseline APK hashes](232c895-APKs.sha256) for [run 50277735782](https://github.com/ScivizLabVienna/QuestAi/actions/runs/50277735782). These identify the individual APKs inside the archive. Other runs can use new signing keys, so compare a rebuild with its own recorded hashes.

### From source

The verified configuration uses JDK 17, installed Gradle 8.9, Android Gradle Plugin 8.7.3, SDK 35, build-tools 34.0.0, NDK 27.2.12479018, CMake 3.22.1 and Khronos OpenXR loader 1.1.53. Configure ANDROID_HOME or android/local.properties and add platform-tools to PATH. There is no Gradle wrapper. Compare with [the workflow](../.github/workflows/verify.yml) when updating tools.

Local Gradle builds reuse the same filename for both pieces. This PowerShell example stages them separately under the ignored build directory. Use a consistent signing key for the device test series.

```powershell
gradle --version
New-Item -ItemType Directory -Force -Path build/rehearsal | Out-Null
foreach ($piece in @('tide', 'lattice')) {
    gradle -p android --no-daemon "-Ppiece=$piece" :app:assembleMotionDebug
    if ($LASTEXITCODE -ne 0) { throw "Gradle failed for $piece" }
    Copy-Item android/app/build/outputs/apk/motion/debug/app-motion-debug.apk "build/rehearsal/$piece-motion-debug.apk" -ErrorAction Stop
}
Set-Location build/rehearsal
```

### Confirm identity and permissions before installation

From the directory containing the extracted or staged APKs, record hashes and inspect the packaged application. The following Windows example assumes build-tools under ANDROID_HOME. On Linux use the corresponding executables without the Windows suffixes.

```powershell
$BuildTools = Join-Path $env:ANDROID_HOME 'build-tools/34.0.0'
Get-FileHash -Algorithm SHA256 ./*-motion-debug.apk
foreach ($apk in @('tide-motion-debug.apk', 'lattice-motion-debug.apk')) {
    & "$BuildTools/apksigner.bat" verify --verbose $apk
    if ($LASTEXITCODE -ne 0) { throw "Signature verification failed for $apk" }
    & "$BuildTools/aapt.exe" dump badging $apk
    if ($LASTEXITCODE -ne 0) { throw "Cannot inspect $apk" }
}
```

Check the exact application ID below. For an automated check from the repository root in a POSIX shell with aapt on PATH, use `aapt dump badging build/rehearsal/tide-motion-debug.apk | sh tests/check_permissions.sh motion`. Repeat for Lattice. Pass the corresponding flavor when checking optional profiles.

| Profile | Hardware | Required sensor declarations in addition to head tracking | Should be absent |
|---|---|---|---|
| motion | 2, 3S | Required oculus.software.handtracking feature and com.oculus.permission.HAND_TRACKING | Internet, generic camera, headset camera and microphone |
| sound | 2, 3S | As above plus android.permission.RECORD_AUDIO | Internet, generic camera and headset camera |
| vision | 3S | Hand tracking feature and permission, android.permission.RECORD_AUDIO and horizonos.permission.HEADSET_CAMERA | Internet and generic camera |

## 3. Install and start the exact activity

Run each installation only on the selected development device. Check each result for success. A signature conflict can occur between CI runs or between local and CI builds. Prefer rebuilding with the existing key or using a separate test device. Do not silently uninstall or clear app data.

```powershell
adb -s "$QuestSerial" install -r ./tide-motion-debug.apk
if ($LASTEXITCODE -ne 0) { throw "Tide installation failed" }
adb -s "$QuestSerial" install -r ./lattice-motion-debug.apk
if ($LASTEXITCODE -ne 0) { throw "Lattice installation failed" }
adb -s "$QuestSerial" shell pm path org.scivizlab.artwork.ptide.motion
adb -s "$QuestSerial" shell pm path org.scivizlab.artwork.plattice.motion
```

Start filtered logs in a second terminal with the same device variable set. Stop the stream with Ctrl+C. Inspect locally and retain only relevant, redacted observations.

```powershell
adb -s "$QuestSerial" logcat -T 1 -v threadtime 'QuestArtwork:V' 'AndroidRuntime:E' '*:S'
```

Have the wearer put on the headset and keep it awake. **Launch one work at a time**. Run the second command only when the first rehearsal is complete.

```powershell
adb -s "$QuestSerial" shell am start -W -n org.scivizlab.artwork.ptide.motion/org.scivizlab.artwork.ArtActivity
```

```powershell
adb -s "$QuestSerial" shell am start -W -n org.scivizlab.artwork.plattice.motion/org.scivizlab.artwork.ArtActivity
```

The `p` before the artwork name is intentional. Use the full Java class after the slash. The application ID changes with the profile and piece while the activity class stays fixed. The same artwork’s flavors share a launcher label. For untethered checks, start with only the intended profiles installed on a clean test device or confirm the package independently. Android start time is not a measurement of the first displayed XR frame.

## 4. Run the wearer rehearsal

Keep the system boundary active. Start stationary in a clear, evenly lit space with a comfortable volume. Leave controllers aside. Stop on discomfort, overheating, serious visual instability or loss of safe tracking. The following is a suggested repeatable sequence for comparing builds. Log observations for each work separately.

| Window | Wearer action | Evidence to collect |
|---|---|---|
| 0–10 s | Rest both hands outside the view. | Stable scene, audible base tone, no stuck hands. |
| 10–30 s | Lift one hand, then the other alone. Curl thumb through little finger in order. Never require two hands. | Each digit moves its own ribbon and modulates its strand group and the level of its own tone. Note the side and digit of any coupling. |
| 30–45 s | Repeat slowly with both hands. Fan, close and reopen without a pinch. | Tide expands on opening. Lattice contracts on curl. Check for sudden jumps or late releases. |
| 45–60 s | Turn palms up, down and toward each other. Move them apart and vary relative height. | Colour, span and tilt change smoothly. Neither hand should require a grab state. |
| 60–75 s | Sweep sideways, lift, extend and retract separately. Repeat with the head still and then turning gently. | Observe depth jitter, drift, responsiveness and scene stability. |
| 75–90 s | Overlap hands briefly, hide one fingertip, lower one hand and return. | Missing segments disappear. A remaining hand can keep playing. Check for false accents or a velocity spike on return. |
| Separate checks | Open system UI, return, remove and re-wear, then recenter while stationary. | No stale hands or sustained finger tones. Note any displacement of the sculpture in LOCAL space. |

After the no-pinch sequence, optionally bring the thumb near each fingertip independently. Check the proximity effect without assuming physical force. Use a separate rehearsal for optional sensors.

**Untethered check** — Close the work and confirm that its process has exited. For example, after a successful Tide launch, verify that `adb -s "$QuestSerial" shell pidof org.scivizlab.artwork.ptide.motion` returned a PID while running and no longer does after exit. Disconnect USB, turn off Wi-Fi in the headset and start the work again from the headset library. Without evidence of a fresh process, report a relaunch only. Repeat the core sequence. Distinguish relaunch, resume and a separate reboot trial. A cached session that merely survives disconnection does not establish offline cold launch. Restore the operator’s settings after the trial. ADB observations from the tethered run cannot be silently carried over to this one.

## 5. Profile without confusing measurements

First collect a short correctness baseline. Then compare a candidate using matching poses, device, lighting, refresh mode, build type, sensor profile, charging state and workload. A useful starting design is two minutes of warm-up, three repetitions of the 90-second sequence, then a sustained run matching the intended exhibition duration. These durations are proposals. Report the actual durations and run order. Alternate baseline and candidate order where practical.

| Metric | Measurement method | Keep distinct |
|---|---|---|
| Display and rendering | Record actual refresh, app frame rate, stale frames and CPU/GPU timings using OVR Metrics Tool or a supported equivalent. Record duration and the exact counter names. | Display Hz, submitted app frames and fresh sensor updates differ. At 72 Hz the period is 13.89 ms. Compute 1000 / measured Hz instead of assuming 72. |
| XR thread | In an instrumented build, time joint queries, feature extraction, inference and submission with a monotonic clock. Record xrWaitFrame and swapchain blocking separately. | CPU submission time cannot establish GPU completion. Keep GPU timing separate. |
| Hand coverage | During scripted in-view windows count tracked, valid tip positions per digit divided by eligible focused samples. Report denominators. Count missing calls, inactive hands and source rejection separately. | Coverage is availability. Positional accuracy needs reference coordinates. Deliberate occlusion is a separate interval. |
| Recovery | Mark the controlled reveal and time to the first of a declared number of consecutive tracked samples. Record failed recoveries too. | Without a known reveal time, report invalid-gap duration and label it accordingly. |
| Physical response | For motion-to-photon or motion-to-sound use a synchronized physical reference and apparatus with known resolution. Report the method, number of trials and uncertainty. | A filtered control timestamp, predicted display time, log timestamp or camera frame age alone cannot establish end-to-end delay. |
| Memory, heat and battery | Sample process PSS at matched points, record thermal status and throttling where available, and note battery change over a stated unplugged interval. | USB power, trace overhead and initial device temperature can distort comparisons. Battery percentage points per hour are not watts. |

Examples for a tethered test. Replace the package for other profiles. If an OS service is unavailable, record that fact.

```powershell
adb -s "$QuestSerial" shell dumpsys meminfo org.scivizlab.artwork.ptide.motion
adb -s "$QuestSerial" shell dumpsys thermalservice
adb -s "$QuestSerial" shell dumpsys battery
```

The baseline has sparse error logging. Detailed per-digit counters and timing spans above are **instrumentation proposals**. Summarize locally, outside the render loop, without retaining hand paths, room imagery or audio. Averages alone can hide a stalled frame. Report p50, p95 and worst values or event counts when the sample size permits. Record unavailable metrics explicitly.

## 6. Diagnose the first failing layer

| Symptom | Check first |
|---|---|
| Android reports a start but the wearer sees nothing | Confirm headset awake and worn, actual package and activity, OS prompts, Android resume, window focus, OpenXR session focus and valid head pose. Inspect QuestArtwork errors. |
| Visible sculpture but missing hands | Confirm device hand tracking, required manifest feature, XR_EXT_hand_tracking, system support, per-side tracker creation and tracked flags. Check data-source rejections when the additional extension is present. A one-sided tracker can still initialize successfully. |
| Fingers jump or light up after losing tracking | Inspect tracker gaps and frame interval, finger validity, reference-space changes, per-digit velocity rejection and smoothing. Test one hand at a time before any global filter change. |
| Audio sounds late or clicks | Compare the visual ribbon, filtered accent, oscillator envelope and output stream separately. Check audio routing and whether a focus change reset the worker. |
| Microphone or vision appears inert | The motion version plays sound without microphone access. Other variants ask on first creation per package. Check later grants in system settings. Test denial and regrant. Add freshness counters if needed. |
| Vision scene stays dark | The background is intentionally virtual. The 3S worker expects passthrough vendor metadata and a 1280 × 960 YUV stream. It samples 32 × 24 luminance cells. Verify actual frame arrival, lighting and exposure before attributing changes to objects. |
| Frame times worsen late | Compare matched early and late windows, heat, clocks, stale frames and optional worker load. Re-run motion alone before changing inference precision. |

## 7. Close the loop

Copy [the template](../benchmarks/TEMPLATE.md) into a file such as `benchmarks/YYYY-MM-DD-q2-tide-motion-shortsha.md`. Include the exact tested source and APK hashes, test method and the next step. Keep raw logs, device IDs, traces, recordings, keys and APK files out of commits. Link the report to the experiment branch. If a probe changed timing, keep it separate from the baseline.
