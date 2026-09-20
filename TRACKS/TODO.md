# TODO — Genum_SELF_BALANCE_CAR

> 🔁 **RESUME POINT (2026-09-19): `TRACKS/NEXT-SESSION.md`** — R-20 (v1.2.4) +
> R-20b (v1.2.5) shipped & pushed: status dedupe, static link bars, and the
> change-gated periodic redraw (status AND extras) that fixes AUTO flicker.
> Open: flash + verify (compile figures CI-verified 2026-09-20).

> 🔁 **ROUND-6 HANDOFF (2026-09-17):** SB-13 IMPLEMENTED (v1.2.1, compile
> 1,132,863 B/86%, RAM 46,448 B). Run sheet + failsafe:
> `guide/DEVICE-ROUND-6-2026-09-17.md`; verify SB-V14. Scope: `Oled_1_3::begin()`
> remote-style framed company greeting (inverted box + product name + version +
> vendor). NO drive/balance/protocol changes.

> 🔁 **ROUND-4 HANDOFF (2026-09-16):** SB-12 IMPLEMENTED + pushed (`a7e7a39`, v1.2.0,
> compile 1,132,759 B/86%). Run sheet + failsafe note: `guide/DEVICE-ROUND-4-2026-09-16.md`.
> Remaining: owner flash + device verify (SB-V13) + the older SB-4/SB-5 device rows.
> Scope: FW_NAME → `Self Balancing Bot`, OLED H1 5x8 width fallback. Boot-splash
> metadata comes along for free (already name/version/vendor via FW_*). NO drive/
> protocol changes.

> Ordered, actionable. Owner flashes via Arduino IDE; verify headless compile first.
> Ecosystem-shared items live in `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` (A-*/W-*)
> and the remote's `TRACKS/TODO.md` (R-*); referenced, not duplicated.

> 🔁 **ROUND-3 HANDOFF (2026-09-16):** SB-9..SB-11 IMPLEMENTED + pushed (`98efbac`,
> v1.1.0, compile 1,132,727 B/86%). Remaining SB-4/SB-5 (remote pair-matrix row + app
> AUTO panel) are **device-verify only**. Failsafe run sheet:
> `guide/DEVICE-ROUND-3-2026-09-15.md` §4 + `guide/FAILSAFES.md` F-25/F-26. Next AI
> resume point: `guide/SESSION-HANDOFF-2026-09-14.md`.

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

## P3 — device-round-2 OLED fleet consistency (IMPLEMENTED 2026-09-15 — compile PASSED 86% = 1,132,487 B; DEVICE VERIFY PENDING)

- [x] **SB-8 · OLED unified standard (fleet pass)** ✅ implemented 2026-09-15 (compile
      PASSED 86% = 1,132,487 B) — `Oled_1_3.cpp` aligned with the fleet standard:
      dynamic per-car H1 **`SELF-BALANCE CAR`** in bold `u8g2_font_6x13B_tr` +
      underline separator, `Mode : <name>` H2 (`u8g2_font_6x10_tr`, 5x8 fallback) +
      underline, computed body grid, dynamic COMING SOON / IN PROGRESS centering
      (`u8g2_font_9x18B_tr` with fallbacks, no trailing dots). Splash, pin map and
      the AUTO live dashboard unchanged. NO behaviour/drive change — OLED-only.
      ⏳ Owner: flash + visual confirm next device round.

## Device-round-3 (owner test report 2026-09-15) — NOTE LOGGED

> Full run sheet: `guide/DEVICE-ROUND-3-2026-09-15.md`. Owner rule: docs BEFORE code —
> this section is the SB part of the round-3 note. Scope freeze: OLED + Config metadata
> only, no drive/mode/registry/protocol changes.

- [x] **SB-9 — 4WD4M body one line too low** — owner report: "you shifted all three line
      from the status line, bring them up." The 4WD4M/2WD1M dashboard draws
      Status/Speed/BT at `lineBaseline[1..3]`, leaving grid row 0 blank and pushing all
      three rows down one line (and row 4 bottom below `usableBottom`). Fix: draw on
      `lineBaseline[0..2]`; keep signal bars at `bodyBottom-2`.
      ✅ IMPLEMENTED 2026-09-15 — compile PASSED 1,132,727 B (86%) / RAM 46,448 B; DEVICE
      VERIFY PENDING.
- [x] **SB-10 — Metadata + vendor splash** — `Config.h` gains `FW_NAME "Self Balance Car"`
      (folder-derived), `FW_VERSION`, `FW_VENDOR "GENUM SOLUTIONS PVT. LTD."`; boot splash
      shows name + version + vendor (mirror the remote greeting); OLED H1 renders from the
      project name metadata. ✅ IMPLEMENTED 2026-09-15 (v1.1.0) — compile PASSED.
- [x] **SB-11 — Mark parity + WIP wording** — unified phrases `COMING SOON` / `WORK IN
      PROGRESS` with the fleet font cascade (9x18B → 6x13B → 5x8; WIP is single-line and
      lands the largest font that fits). ✅ IMPLEMENTED 2026-09-15 (v1.1.0) — compile
      PASSED.

## Device-round-4 (owner test report 2026-09-16) — IMPLEMENTED, device verify pending

> Full run sheet: `guide/DEVICE-ROUND-4-2026-09-16.md`. SB part of round-4; docs
> BEFORE code. Owner flash + verify gate after push.

- [x] **SB-12 · Name → `Self Balancing Bot` + H1 width fallback** ✅ implemented
      2026-09-16 (compile PASSED 86% = 1,132,759 B) — `Config.h` FW_NAME
      `"Self Balance Car"` → `"Self Balancing Bot"` (v1.2.0); the OLED H1 renderer
      now drops to `u8g2_font_5x8_tr` when the name exceeds `usableW` (mirrors the
      H2 fallback; keeps `h1X` ≥ 0). README changelog + storyboard header line
      updated. Verify SB-V13.

## Done

- [x] **2026-09-14 · Repo initialized** — `genumsolutions/Genum_SELF_BALANCE_CAR`
      (private, `main`), root commit from the working folder; secrets sweep CLEAN;
      fleet `.gitignore` (secrets.h guarded, build artifacts ignored).

---

## R-17 (owner review 2026-09-18) — fleet unification with Genum_WIRELESS_CAR — v1.2.2, COMPILE PASSED, DEVICE VERIFY PENDING

Owner: make this bot match the wireless car's UI/UX standard (same company, same
remote + app). Unified OLED family spec: **1.3" SH1106 128×64 · H1 6×13B · H2 6×10 ·
body 5×8 · splash = name (7×13B, y24) · v<VER> (6×10, y40) · vendor (5×7, y56)**.

- **[x] Boot splash** → the remote/wireless-car three-line identity screen (was the
  round-6 inverted-box variant). Same fonts + baselines as `Genum_REMOTE_ESP32`.
- **[x] BT name** `CAR_ESP` → **`BALANCE BOT`** (fleet convention: FW_NAME upper-cased;
  the two cars can never collide in the pairing list again).
- **[x] Pronto sync** `STATE_INTERVAL_MS` 4000 → **1500 ms** (mirrors wireless v1.8.0).
- **[x] Modes** 4WD4M LIVE (fleet-common drive, already LIVE here); AUTO stays LIVE
  (this bot's own balance drive); all other modes CS.

**Compile (default partition, per TRACKS): 1,136,651 B (86%) / RAM 46,448 B (14%) —
0 errors.** Owner: flash via Arduino IDE → splash `Self Balancing Bot` / `v1.2.2` →
pair as **BALANCE BOT** → drive 4WD4M from remote/app + balance via AUTO.

## R-20b — periodic redraw gate (2026-09-19, v1.2.5)
- **Audit finding (same family as the 2WD car's BT-lag flood):** `run()`'s
  periodic path redrew the FULL OLED frame every `OLED_MIN_INTERVAL_MS` (80 ms)
  **regardless of change** — ~12 fps I2C traffic in every mode; in AUTO the
  live OUT/ANGLE extras change every frame, so a status-only gate could never
  have helped (the R-20 change-gate only covered `setStatusText`).
- Fix: composition split into `composeOledFrame()` (extras into `extraInfo_` +
  AUTO tilt into `statusText_`, no drawing); periodic path →
  **`drawOledStatusPeriodic()`** — composes, compares status AND extras against
  the last-drawn snapshots (`lastOledStatus_`/`lastOledExtra_`), draws only on
  change. Event paths (`setStatusText`/`buildAndSendExtraBuf`) still paint
  immediately and refresh the snapshots (no redundant frame).
- Steady state = **zero** redraws; drive/PID/connect events = instant.
- Compile: ✅ CI-verified 2026-09-20 (arduino compile-sketches, default partition, core 3.3.11): **1,136,611 B (86%) / RAM 46,512 B (14%)** — 0 errors. Single build covers v1.2.4→v1.2.5 as pushed (R-20 + R-20b periodic gate both in source).
- Verify (owner): AUTO balancing — status line stops flickering between
  "Left"/"Right"; dashboard still updates when OUT/angle actually change;
  4WD4M/2WD1M unaffected (bar/status behaviour unchanged).

## R-20 — status dedupe + link bars (2026-09-19, v1.2.4, UNPUSHED)
- **Status line dedupe (owner: "dont flood that line with lots of instant message,
  literally flickering")**: 4WD4M's per-token `setStatusText` repaint (30 ms drive
  cadence) is now change-only — OLED repaints on a real status change, not every
  drive token.
- **Link bars (fleet rule)**: static per connected state (empty/low/mid/high) in the
  two live modes (4WD4M + 2WD1M); removed the pct mis-parse (extras were read as a
  0..100 gauge); NAV/AUTO/menus never draw bars.
- Compile: covered by the R-20b build above (single CI build, v1.2.4→v1.2.5).
- Verify (owner): drive 4WD4M — status line calm, signal bar steady while connected.

## R-18 — OLED row-fit (2026-09-18, v1.2.3, pushed `636dc9e`)
- **Fixed:** 4-row body grids bottom-anchored — header paddings −1 px each, rows
  touch (gap 0) rather than overflow; last glyph bottom ≈ y61 vs border y63.
  Owner-reported AUTO-mode bottom-row overlap resolved by construction.
- Compile: 1,136,495 B (86%) / RAM 46,448 B — 0 err 0 warn.
- Verify (owner): **AUTO** dashboard — all PID rows (Angle/P/D/OUT/I/OFF) inside the
  frame; splash **v1.2.3**.
