# Working on QuestAi

Start with [HANDOVER.md](HANDOVER.md). Its opening block is the copyable brief for a new hardware or research agent. Read [README.md](README.md) for the artistic controls and model format, then [TESTS.md](TESTS.md) for the current evidence.

- **With a headset** — follow [the device runbook](docs/HEADSET_TESTS.md). Establish an unmodified motion baseline before tuning. Copy [the blank report](benchmarks/TEMPLATE.md) for each device and experiment.
- **Without a headset** — run the host tests, reproduce the simulated performance or design a bounded experiment using [the annotated references](docs/REFERENCES.md). Label the result as host or simulated.
- **Before editing** — check local changes, current main, open issues and pull requests. Preserve other work. Coordinate overlapping changes in a branch and reference the tested commit in the report.
- **Keep the exhibition standalone** — hands only, no mandatory pinch, no app network access, no PC inference or downloads. Preserve separate finger signals, sensor denials and one-handed use. Keep platform tracking, permissions and boundaries intact.
- **Keep observations private** — never commit device identifiers, signing material, private recordings, hand trajectories or unreviewed logs. Use synthetic fixtures for reproducible gesture tests.
- **Before handing back** — run the checks relevant to the change, list precisely what was verified, name any skipped tests and describe one concrete next experiment. A built APK, a simulated pose and a result observed by a wearer are different kinds of evidence.
