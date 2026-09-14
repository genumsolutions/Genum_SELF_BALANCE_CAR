# GUIDE — Genum_SELF_BALANCE_CAR (fleet role)

> What this car is in the GENUM fleet, what it supports, and its roadmap. For build
> details and the full protocol reference, see `../Readme.md`.

## 1. Role

The **original protocol donor**: this car's ModeManager established the fleet contracts
everyone else now implements —

- `STATE;MODE=<token>;SPD=<n>;STATUS=<status>` broadcast (4 s period, on change, on
  `REQ_STATE`) — the remote's entire dashboard-sync model.
- Canonical mode tokens `MODE_CMDS[]`: `BT ESP_SER ESP_CLI PATH OBS_US OBS_IR MAN AUTO
  2WD1M`.
- AUTO telemetry `TEL;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..;ANGLE:..` (250 ms) — the remote's
  AUTO dashboard and the app's PID panel both render from this.
- Partial tuning tokens (`Kp=`, `Ki=`, `Kd=`, `OUT=`, `OFF=`) and legacy commands
  (`PID:...`, `CAL:OFFSET`, `GET:PID`).

Today it is the **balance platform**: two-wheeled MPU6050 + PID balancing with runtime
tuning from either the ESP remote (AUTO dashboard + calibration) or the app (PID
sliders).

## 2. Capability matrix (as seen by controllers)

| Controller | Works today | Notes |
|---|---|---|
| ESP remote (`Genum_REMOTE_ESP32`) | ✅ pairing, drive, AUTO PID dashboard, calibration | legacy `isModeAvailable()` treats BT/AUTO/2WD1M as available; no `CAP=STUB` yet (see TODO SB-1) |
| App remote screen | ✅ BT drive + AUTO PID panel | same stub-blindness until SB-1 |
| Website `/robocar` | ❌ | WiFi/webserver stack not present in this repo (SERVER/CLIENT are enum stubs) |

## 3. Roadmap

1. **SB-1 stub registry** — adopt the wireless car's T-24 pattern (`isStub` per mode +
   `;CAP=STUB` on STATE) so the remote and app show COMING SOON from car truth.
   Proposed live set: **BT + AUTO**. This is the highest-leverage item: it makes every
   controller honest about this car with zero controller-side code changes (R-10
   fallback + app already parse the flag).
2. **SB-3 compile re-verify** — record a fresh build baseline in `INDEX.md`.
3. **SB-4/SB-5 device QA** — feed the remote's R-3 pair-matrix and the app's test
   matrix; expected to PASS given this car defined the protocol.
4. **Later:** WiFi provisioning parity if a webserver mode is ever wanted here — the
   wireless car's T-23 (`WIFICFG` over BT) is the template.

## 4. Relationship to other fleet docs

- `Genum_REMOTE_ESP32/TRACKS/GUIDE.md` §2 — this car's row in the remote's
  capability matrix.
- `Genum_WIRELESS_CAR/TRACKS/` — the T-23/T-24 patterns this car should adopt (SB-1).
- `genumsolutions-app/mobile/src/config/roboCarCatalog.ts` — the app's catalog of this
  car's modes/protocol; keep in sync with any token changes.
