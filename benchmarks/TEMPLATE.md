# QuestAi experiment · replace with one testable question

Copy this file before editing. Use one device, artwork and profile per report. Distinguish physical device measurements, wearer observations, synthetic tests and literature estimates. Leave unavailable cells as “unmeasured” with a reason. Never substitute zero for missing data.

## Context

| Field | Record |
|---|---|
| Date, run label, evidence class | |
| Question and predeclared improvement criterion | |
| Baseline and candidate source SHAs, branch or PR | |
| Build run links, variant, model, app ID and APK SHA-256 for each | |
| Headset model, Horizon OS, Android API, actual refresh mode | |
| Runtime extensions used, hand tracking settings and optional grants | |
| Lighting, seated or standing, audio route, boundary active | |
| Starting charge, charging state, temperature and network state | |
| Tool versions, instrumentation, calibration and timing uncertainty | |
| Warm-up, repetitions, ordering, exclusions and actual durations | |

## Reproduction

List exact commands with device IDs replaced by placeholders. Name the one intentional change. Link the [rehearsal sequence](../docs/HEADSET_TESTS.md#4-run-the-wearer-rehearsal) and list any deviations.

## Functional observations

| Scenario | Baseline | Candidate | Failure details or evidence |
|---|---|---|---|
| Worn start, both eyes, sound | | | |
| Left only, right only, ten individual fingers without pinch | | | |
| Fingers fan and curl, palms roll, hands sweep, separate and tilt | | | |
| Partial tracking, occlusion, recovery, false accents | | | |
| Pause, focus loss, removal, resume and recenter | | | |
| Cold launch with USB disconnected and Wi-Fi off | | | |
| Optional sensors denied, allowed and changed | | | |
| Sustained run and comfort | | | |

## Measurements

Include units, sample counts, observed interval and exact metric definition. Report p50 and p95 where meaningful. Include the number of failed trials. For finger coverage use tracked samples / eligible in-view samples per digit, left thumb through little then right thumb through little. A missing physical reference means end-to-end latency or absolute accuracy remains unmeasured.

| Metric | Baseline | Candidate | Method, sample count and uncertainty |
|---|---|---|---|
| Display Hz, app FPS, stale frames / interval | | | |
| CPU work, waits and GPU time separately in ms | | | |
| Joint query, feature extraction, inference in ms | | | |
| Tip coverage per digit, invalid gaps, false accents | | | |
| Recovery after a controlled reveal in ms | | | |
| Motion-to-photon and motion-to-sound in ms | | | |
| Process PSS in MiB, start and end | | | |
| Thermal state and throttling, early versus late | | | |
| Unplugged battery change and elapsed time | | | |
| Optional sensor availability and time since worker update | | | |

## Decision

- Keep, revise, revert or inconclusive. Explain the evidence and trade-offs.
- State untested devices, unmeasured metrics, regressions and possible confounders.
- Give the known-good revision, rollback procedure and next smallest experiment.
- Check the report for device identifiers, personal data and raw sensor content before sharing.
