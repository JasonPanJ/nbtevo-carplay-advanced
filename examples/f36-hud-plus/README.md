# HUD Plus for 6WB + NBTEVO

This optional process addon draws a 192 × 96 tachometer on the extended HUD MAP area while guidance is idle. It uses the existing CarPlay Advanced addon ABI and clusterhud client. The service owns all MOST output. Turn guidance stays on the native drawing path.

The worker and renderer match [NBTEVO-CARPLAYHUD H6.6](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/tree/H6.6), based on [CarPlay Advanced 2.0.0-rc.1](https://github.com/st1ng/nbtevo-carplay-advanced/tree/v2.0.0-rc.1). The example lives outside the default build and requires a host telemetry producer. The stock host leaves the worker waiting for data.

![Full, compact and digital HUD Plus layouts in day and amber palettes](https://raw.githubusercontent.com/JasonPanJ/NBTEVO-CARPLAYHUD/H6.6/docs/hud-plus.png)

Offline render of all three layouts, with the driving mode label hidden.

## Try it on a host

Use local checkouts of [clusterhud-service 0.5.21](https://github.com/st1ng/clusterhud-service/tree/v0.5.21) and [HUD Plus 1.0.9](https://github.com/LeongKY/HUD-Plus/tree/v1.0.9). The latter supplies the unchanged MIT-licensed `src/mhud_data.h`, `src/sltypes.h` and `src/util.c`. No downloads, head unit, vehicle data or cross-compiler are needed during the test.

From the CarPlay Advanced checkout with Python 3 and a Clang-compatible host compiler, run

```sh
python3 examples/f36-hud-plus/check.py --cc clang \
  --clusterhud ../clusterhud-service --hud-plus ../HUD-Plus
```

On Windows use `python` and pass the path to LLVM-MinGW's host gcc wrapper with `--cc`. The script generates `out/m_geometry.h` in a temporary directory alongside the test binaries and rendered frames.

- `rev.c` yields to navigation, video and factory output. If the service reports a free display before the matching release event arrives, the worker waits up to 200 ms for that event. The fast recovery path checks three further polls at 50 ms intervals and requires a newer sample before reclaiming the display.
- `m1.h` draws a full tachometer, compact gear view or digital RPM view. The first two show the drive mode for 15 seconds after a change. The initial reading is silent. `m_geometry.py` precomputes 8 × 8 pixel coverage for the curved scale and `m_smooth.h` renders it with integer arithmetic.
- `test_sampling.c` compares 100 polling phases at two producer intervals and tests wraparound. A shorter sample age only measures time to read the data. It gives no optical latency guarantee.
- `rev_host.c`, `test_resume.c`, `test_live.c` and `test_m1.c` cover service loss, 55 factory handoff trials, stale data, mode expiry, 46,200 adjacent RPM changes and 5,279 encoded 6WB frames.

## Integration boundary

The [reference host](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/blob/H6.6/integration/rc1-host.patch) publishes a timestamped `RevData` record about every 100 ms with gear, RPM, drive mode and factory navigation status. It observes the idle handoff file and exposes settings 3 (enable), 4 (compact) and 5 (digital). The tests simulate these inputs.

The [RC1 comparison and integration patches](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/blob/H6.6/docs/RC1-COMPARISON.md) include a [service patch for v0.5.21](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/blob/H6.6/integration/clusterhud-0.5.21-H6.6.patch) with regression tests. The separate [H6.6 service](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/tree/H6.6/f36.7-h6-clusterhud) clears the previously used bitmap planes on a normal exit, combines distance and street in one field and guards any removal during a factory warning. These changes are outside this example. Copying the worker into a stock installation cannot reproduce the integrated behavior.

In the [integrated H6.6 field test](https://github.com/JasonPanJ/NBTEVO-CARPLAYHUD/blob/H6.6/docs/VALIDATION.md) on one 2019 F36 with 6WB, NBT Evo and a factory windshield HUD, the driver reported no tachometer remnants during guidance and no remaining distance during warnings. Both HUD Plus warnings appeared without overlap, including one where the service skipped removal after a conflict. Service acknowledgements alone cannot establish what appeared on the windshield. Other configurations remain unverified.
