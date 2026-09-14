# TODO — Genum_SELF_BALANCE_CAR

> Ordered, actionable. Owner flashes via Arduino IDE; verify headless compile first.
> Ecosystem-shared items live in `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` (A-*/W-*)
> and the remote's `TRACKS/TODO.md` (R-*); referenced, not duplicated.

## P0 — parity with the fleet (v1.4.0 concepts)

- [x] **SB-1 · Stub registry + live-mode lockdown** ✅ implemented 2026-09-14 —
      `ModeEntry`/`MODE_REGISTRY[9]` in `ModeManager.h` (SB-1); live set decision:
      **BT + AUTO only**; stubs announce `;CAP=STUB` on `STATE;` lines (fleet
      contract, remote R-10 consumes it); drive/`SPD`/`#` gating on accepted paths;
      failsafe refresh only on accepted commands; failsafe/stub OLED frame = clean
      `COMING SOON`. Live modes: **BT + AUTO**.
- [x] **SB-2 · Web-page/`ESP_SER` reality check** ✅ folded into SB-1 — no WiFi stack
      in this repo; ESP_SER/ESP_CLI marked stub-only via the registry (no code
      breakage on controllers, remote uses car truth). Cheapest path taken.
- [x] **SB-3 · Compile re-verification** ✅ 2026-09-14 — **1,131,823 B flash (86%)**,
      RAM ~46,440 B (14%), compiles clean (arduino-cli + core 3.3.11). Recorded in
      this TODO + `CATALOG.md` + `../Readme.md` (Build Metadata + changelog).

## P1 — fleet pairing QA

- [ ] **SB-4 · Remote pair-matrix row** — remote R-3 lists "self-balance re-verify":
      pairing (`CAR_ESP`), AUTO dashboard (PID/OUT/OFF sliders + `TEL;` live angle),
      calibration flow (joystick-1 push), drive handoff AUTO↔BT, `STATE;` sync. Record
      in remote `GUIDE.md` §2 and here. ⏳ **Owner: flash + device round required.**
- [ ] **SB-5 · App remote screen row** — verify the app's AUTO PID panel against this
      car (it was the original target of `Kp=/Ki=/Kd=/OUT=/OFF=` tokens). ⏳ **Owner:
      device round required.**

## P2 — polish (P0 done)

- [x] **SB-6 · TRACKS CATALOG.md** ✅ created 2026-09-14 — pin map, registry table
      (live/stub), command protocol (incl. R-4 NACK), dependencies, constants,
      persistence keys, in the fleet quick-scan format.
- [x] **SB-7 · Test-round template** ✅ created 2026-09-14 — `DEVICE-TESTS.md` in the
      fleet format (remote-first R1: Stages A flash+pairing / B remote (AUTO dashboard,
      calibration, gating, NACK) / C app PID panel / D failsafe+stability, SB-V gates).
      ⏳ **Owner: fill results at the first flash round.**

## Done

- [x] **2026-09-14 · Repo initialized** — `genumsolutions/Genum_SELF_BALANCE_CAR`
      (private, `main`), root commit from the working folder; secrets sweep CLEAN;
      fleet `.gitignore` (secrets.h guarded, build artifacts ignored).
