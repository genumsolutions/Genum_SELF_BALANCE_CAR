# Genum_SELF_BALANCE_CAR — TRACKS

> **Entry point for the self-balance car's tracking docs.** Docs only — no firmware in
> this folder. Usage reference stays in `../Readme.md` (complete) and `../storyboard.md`
> (OLED storyboard); this folder tracks *work*.

## Status snapshot (2026-09-14 — repo initialized, baseline)

> ✅ **2026-09-14:** repo created (`genumsolutions/Genum_SELF_BALANCE_CAR`, private,
> branch `main`). Source is the v1.0.x baseline as documented in `../Readme.md`
> (2026-08-11/12 BT + state-fix batch included). No code changed since; compile-clean
> status per README (1,131,435 B flash / 46,440 B RAM — re-verify at next code change,
> first build of a fresh clone rebuilds the core and takes several minutes).
>
> The fleet's protocol source of truth (`STATE;MODE=..;SPD=..`, `TEL;Kp:..`…,
> `MODE_CMDS[]` tokens) was originally built against THIS car's ModeManager — the
> wireless car and the remote both derive from it.

| Item | Value |
|---|---|
| Firmware version | **v1.0.x baseline (unversioned; README changelog is the record)** |
| Role | Bluetooth SPP **slave** (`CAR_ESP`, PIN `1234`); two-wheeled self-balancing robot |
| Modes (9) | `BT ESP_SER ESP_CLI PATH OBS_US OBS_IR MAN AUTO 2WD1M` — **AUTO (PID balance) + BT are the real ones**; the rest are enum stubs that accept tokens but have no behavior |
| Primary controllers | ESP remote (AUTO dashboard: PID/OUT/OFF tuning, calibration flow) + app remote screen (PID sliders) |
| Safe behavior | failsafe motor stop after `FAILSAFE_TIMEOUT_MS` (3000 ms) without commands; boot restore of mode + speed from NVS; soft BT watchdog (2 min hard-restart window); voltage guard optional (`VOLTAGE_MONITOR_PIN`) |
| Persistence | Preferences ns `botcfg`: PID `kp/ki/kd/off/lastOut` + boot state `lastMode`/`lastSpeed` (debounced writes, background save task) |
| Build | 1,131,435 B flash / 46,440 B RAM — `arduino-cli compile --fqbn esp32:esp32:esp32` (per README baseline) |

## File map

| File | What it is | Read when |
|---|---|---|
| `INDEX.md` | This file — snapshot + rules | Every session |
| `TODO.md` | Actionable to-do list | Picking work |
| `GUIDE.md` | Fleet role, capability matrix, roadmap | Planning work |
| `CATALOG.md` | *(pending)* hardware pins, protocol, persistence keys — `../Readme.md` holds these until written | Touching hardware/protocol |
| `DEVICE-TESTS.md` | *(pending)* device round records (created at first flash round) | Testing |

## Rules of use

1. Update the snapshot + `TODO.md` at the end of every session touching this car.
2. Firmware changes are "done" only after headless compile passes **and** a device test
   round is recorded (owner flashes via Arduino IDE).
3. `Config.h` is the single source of truth for pins/timing; never redefine elsewhere.
4. `STATE;`/`TEL;` line formats and mode tokens are fleet contracts — changing them
   requires updating the remote (`Genum_REMOTE_ESP32`) and the app catalog
   (`roboCarCatalog.ts`) in the same change.
