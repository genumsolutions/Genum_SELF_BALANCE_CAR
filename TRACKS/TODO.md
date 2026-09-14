# TODO — Genum_SELF_BALANCE_CAR

> Ordered, actionable. Owner flashes via Arduino IDE; verify headless compile first.
> Ecosystem-shared items live in `Genum_WIRELESS_CAR/TRACKS/INTEGRATION.md` (A-*/W-*)
> and the remote's `TRACKS/TODO.md` (R-*); referenced, not duplicated.

## P0 — parity with the fleet (v1.4.0 concepts)

- [ ] **SB-1 · Stub registry + live-mode lockdown** — mirror the wireless car's T-24:
      registry with `isStub` per mode; announce via `;CAP=STUB` on `STATE;` lines
      (fleet contract, remote R-10 consumes it). Today all 9 tokens are accepted and
      `STATE;` never marks any as stub, so the remote's COMING SOON for this car falls
      back to its legacy table (BT/AUTO/2WD1M available) — which lies about
      ESP_SER/ESP_CLI/PATH/OBS_US/OBS_IR/MAN. Decide the live set first
      (proposal: **BT + AUTO only**, mirroring the wireless car's BT+ESP_SER decision).
- [ ] **SB-2 · Web-page/`ESP_SER` reality check** — the enum has SERVER/CLIENT modes
      with tokens but no WiFi stack in this repo. Either strip the tokens (breaking
      change — coordinate with remote R-10 fallback + app catalog) or mark stub-only
      via SB-1 (no code change on controllers). SB-1 is the cheap path.
- [ ] **SB-3 · Compile re-verification** — baseline numbers in the README predate the
      repo move; run a fresh `arduino-cli compile` and record actual flash/RAM in
      `INDEX.md` (first build is slow — core rebuild).

## P1 — fleet pairing QA

- [ ] **SB-4 · Remote pair-matrix row** — remote R-3 lists "self-balance re-verify":
      pairing (`CAR_ESP`), AUTO dashboard (PID/OUT/OFF sliders + `TEL;` live angle),
      calibration flow (joystick-1 push), drive handoff AUTO↔BT, `STATE;` sync. Record
      in remote `GUIDE.md` §2 and here.
- [ ] **SB-5 · App remote screen row** — verify the app's AUTO PID panel against this
      car (it was the original target of `Kp=/Ki=/Kd=/OUT=/OFF=` tokens).

## P2 — polish (only after P0)

- [ ] **SB-6 · TRACKS CATALOG.md** — promote the pin map, protocol summary, and
      persistence keys from `../Readme.md` into the quick-scan catalog format the
      other repos use.
- [ ] **SB-7 · Device-test round record** — create `DEVICE-TESTS.md` at the first
      flash round (format: remote-first, stages + V-gates, like the wireless car's R1/R3).

## Done

- [x] **2026-09-14 · Repo initialized** — `genumsolutions/Genum_SELF_BALANCE_CAR`
      (private, `main`), root commit from the working folder; secrets sweep CLEAN;
      fleet `.gitignore` (secrets.h guarded, build artifacts ignored).
