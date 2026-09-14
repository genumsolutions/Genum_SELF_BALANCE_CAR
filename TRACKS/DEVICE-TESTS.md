# DEVICE TESTS — Genum_SELF_BALANCE_CAR

> Result log for every on-hardware verification round (SB-7). Matrix definitions
> live in the SB registry/CATALOG §3-§4; this file records **runs and outcomes**.
> One section per round; never overwrite a completed round — append a new one.
>
> **Standing order (owner rule 2026-09-13): physical ESP remote FIRST, app remote second.**
> If a Stage A–B check fails, STOP and record the failure before touching the app.

## How to record

- Fill each slot with `PASS` / `FAIL` / `SKIP (reason)` + one-line evidence
  (what you saw/heard, serial line, OLED text).
- Any FAIL → note it in **Incidents** with a W-number and open a TODO item before the next test.
- Evidence format: `(observed: …)`.

---

## Round R1 — ⏳ awaiting first flash (template)

**Build under test:** SB-1 stub registry (BT + AUTO live, `;CAP=STUB` on stub modes,
R-4 NACK). Compile evidence: default partition, 1,131,823 B (86%), RAM ~21%, 0 errors.
**Flasher:** owner, Arduino IDE, ESP32 Dev Module, default partition, 115200 baud.
**Live modes:** `BT` (BLUETOOTH) + `AUTO` (AUTONOMOUS). Stubs: `ESP_SER`, `ESP_CLI`,
`PATH`, `OBS_US`, `OBS_IR`, `MAN`, `2WD1M`.

### Stage A — flash + pairing (physical remote only)

| # | Check | Result | Evidence |
|---|---|---|---|
| SB-V1 | Compile 0 errors (already done headless) | ⏳ PENDING | (headless arduino-cli / core 3.3.11, 86%) |
| SB-V2 | Remote pairs to `CAR_ESP`, PIN 1234, "Connected" on both OLEDs | ⏳ PENDING | |
| — | If pairing FAILS → apply `SerialBT.setPin("1234", 4)` fix if missing, re-flash, re-run SB-V2 only | — | |

### Stage B — remote round (physical remote only; balancing car: clear floor + spotter)

| # | Check | Result | Evidence |
|---|---|---|---|
| SB-V3 | AUTO mode: car balances upright; TEL;Kp/Ki/Kd/OUT/OFF/ANGLE frames live on the remote AUTO dashboard | ⏳ PENDING | (remote displays live angle/PID; serial shows `TEL;…`) |
| SB-V4 | Calibration flow (remote joystick-1 push): sends CFG;Kp/Ki/Kd/OUT/OFF, car replies STATE with whitelisted status; PID sliders move the tune live | ⏳ PENDING | (remote PID sliders modify behaviour; values reported back) |
| SB-V5 | Drive handoff AUTO ↔ BT via mode cycle; both are live (no COMING SOON), `S` always stops; `SPD170` accepted, clamped 100–255 | ⏳ PENDING | |
| SB-V6 | Stub gating: in `ESP_SER`/`PATH`/`OBS_US`/`OBS_IR`/`MAN`/`ESP_CLI`/`2WD1M` send `F`, `SPD150`, `#180` → car does NOT move, OLED `Coming soon`; `S` IS accepted; after ~3 s silence failsafe fires (clock not reset by rejects) | ⏳ PENDING | |
| SB-V7 | `REQ_STATE` → `STATE;MODE=<token>;SPD=<n>;STATUS=<word>`; stub modes append `;CAP=STUB`; unknown mode token → `NACK;E=UNKNOWN_MODE;ARG=<token>` | ⏳ PENDING | (remote shows "Not supported by car" + a parked stub chip) |
| SB-V8 | AUTO runs exempt from silence-failsafe while balancing; switching to BT restores the 3 s stop-on-silence | ⏳ PENDING | |

### Stage C — app round (app remote screen — only after B passes)

| # | Check | Result | Evidence |
|---|---|---|---|
| SB-A1 | App pairs over BT; STATE; sync mirrors mode/speed; AUTO PID panel (Kp/Ki/Kd/OUT/OFF + live angle) tunes this car | ⏳ PENDING | |
| SB-A2 | App drive in BT/AUTO matches remote results; stub modes show "Coming soon" (car truth via CAP=STUB) | ⏳ PENDING | |

### Stage D — failsafe + stability (any transport; do last)

| # | Check | Result | Evidence |
|---|---|---|---|
| SB-V9 | While driving in BT, cut link → car stops within ~3 s; AUTO keeps balancing (registered exempt); link restored → car resumes cleanly, no WDT reboot | ⏳ PENDING | |
| SB-V10 | 30 s idle serial capture: no `task_wdt` error, no `SW_CPU_RESET`; boot-restore returns to the persisted mode+speed | ⏳ PENDING | |

### Round R1 verdict

- **Overall:** ⏳
- **Fails:** (list W-numbers here)
- **Next:** (owner's next actions)

### Incidents

| # | Date | Symptom / observed | Root cause | Resolved by |
|---|---|---|---|---|
| (none yet) | | | | |

---

*Template created 2026-09-14 (SB-7); owner fills results at the first flash round.*