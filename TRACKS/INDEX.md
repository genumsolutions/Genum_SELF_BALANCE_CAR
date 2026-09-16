# Genum_SELF_BALANCE_CAR — TRACKS

> **Entry point for the self-balance car's tracking docs.** Docs only — no firmware in
> this folder. Usage reference stays in `../Readme.md` (complete) and `../storyboard.md`
> (OLED storyboard); this folder tracks *work*.

## Status snapshot (2026-09-17 — after device-round-6 code)

> 🔁 **ROUND-6 (2026-09-17) — SB-13 IMPLEMENTED (v1.2.1, compile **1,132,863 B / 86%
> RAM 46,448 B**).** The boot/company greeting is aligned to the remote's style:
> `Oled_1_3::begin()` now paints a full frame + inverted box carrying the product name
> (autofit 6x13B→5x8), version at `y=46` and `FW_VENDOR` at `y=57` (1400 ms hold). No
> drive/balance/protocol changes. Run sheet + failsafe:
> `guide/DEVICE-ROUND-6-2026-09-17.md`; verify **SB-V14**.
> Commit `868feaa` (pushed, `main`).

> 🔁 **ROUND-4 (2026-09-16) — SB-12 IMPLEMENTED + pushed** (`a7e7a39`, v1.2.0,
> compile **1,132,759 B / 86% RAM 46,448 B**). FW_NAME `"Self Balance Car"` →
> `"Self Balancing Bot"` (round-4 human set); OLED H1 gains the 5x8 width fallback
> (longer name can never overrun `usableW`). No drive/mode-registry/protocol changes.
> Run sheet + failsafe note: `guide/DEVICE-ROUND-4-2026-09-16.md`; verify **SB-V13**
> (splash `Self Balancing Bot` + H1 full-width 6x13B). Baseline facts below still hold.

> ✅ **FLEET ALLOW-ALL/MARK (2026-09-15):** all 9 tokens selectable; live **4WD4M**
> (BT-drive wire token, legacy `BT` alias) + **AUTO**; the other 7 render a named
> `COMING SOON` frame and refuse drive; availability truth broadcast as
> `CAPS;4WD4M:LIVE;…;2WD1M:CS` on connect + mode change (retired `CAP=STUB`).
> Compile PASSED: **1,132,383 B (86%)** / RAM 46,448 B. Device round folds into
> FLASH-CHECKLIST-2026-09-15.
>
> ✅ **2026-09-14:** repo created (`genumsolutions/Genum_SELF_BALANCE_CAR`, private,
> branch `main`). **SB-1**: fleet `ModeEntry`/`MODE_REGISTRY[9]` stub registry —
> live **BT + AUTO**, the other 7 announce `;CAP=STUB` and render a clean
> `COMING SOON` frame; drive gating on accepted paths; R-4 **NACK**
> (`NACK;E=UNKNOWN_MODE;ARG=<token>`) on unknown tokens. Compile PASSED:
> **1,131,823 B (86%)** / 46,448 B RAM.
>
> The fleet's protocol source of truth (`STATE;MODE=..;SPD=..`, `TEL;Kp:..`…,
> `MODE_CMDS[]` tokens) was originally built against THIS car's ModeManager — the
> wireless car and the remote both derive from it.

| Item | Value |
|---|---|
| Firmware version | **v1.2.1 (ROUND-6, compile PASSED 2026-09-17, 86%):** + SB-13 remote-style framed company greeting in `Oled_1_3::begin()` — **1,132,863 B** (on the v1.1.0 SB-9..SB-11 baseline below) |
| Role | Bluetooth SPP **slave** (`CAR_ESP`, PIN `1234`); two-wheeled self-balancing robot |
| Modes (9) | `4WD4M ESP_SER ESP_CLI PATH OBS_US OBS_IR MAN AUTO 2WD1M` — registry (allow-all): **4WD4M + AUTO live**; `ESP_SER ESP_CLI PATH OBS_US OBS_IR MAN 2WD1M` COMING SOON (CS), named frames, drive refused; `CAPS;4WD4M:LIVE;…;2WD1M:CS` broadcast |
| Primary controllers | ESP remote (AUTO dashboard: PID/OUT/OFF tuning, calibration flow) + app remote screen (PID sliders) |
| Safe behavior | failsafe motor stop after `FAILSAFE_TIMEOUT_MS` (3000 ms) without commands (AUTO exempt while balancing); boot restore of mode + speed from NVS; soft BT watchdog (2 min hard-restart window); voltage guard optional (`VOLTAGE_MONITOR_PIN`) |
| Persistence | Preferences ns `botcfg`: PID `kp/ki/kd/off/lastOut` + boot state `lastMode`/`lastSpeed` (debounced writes, background save task) |
| Build | **1,132,863 B flash (86%) / 46,448 B RAM (14%) — v1.2.1 + SB-13 (device-round-6: remote-style framed company greeting), `arduino-cli compile --fqbn esp32:esp32:esp32`** |

## File map

| File | What it is | Read when |
|---|---|---|
| `INDEX.md` | This file — snapshot + rules | Every session |
| `TODO.md` | Actionable to-do list | Picking work |
| `GUIDE.md` | Fleet role, capability matrix, roadmap | Planning work |
| `CATALOG.md` | ✅ SB-6 — pins, registry (BT+AUTO live), protocol incl. R-4 NACK, persistence keys | Touching hardware/protocol |
| `DEVICE-TESTS.md` | ✅ SB-7 template created 2026-09-14 — remote-first R1 (Stages A–D) ready to fill | Testing |

## Rules of use

1. Update the snapshot + `TODO.md` at the end of every session touching this car.
2. Firmware changes are "done" only after headless compile passes **and** a device test
   round is recorded (owner flashes via Arduino IDE).
3. `Config.h` is the single source of truth for pins/timing; never redefine elsewhere.
4. `STATE;`/`TEL;` line formats and mode tokens are fleet contracts — changing them
   requires updating the remote (`Genum_REMOTE_ESP32`) and the app catalog
   (`roboCarCatalog.ts`) in the same change.
