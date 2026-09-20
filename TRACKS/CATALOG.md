# CATALOG — Genum_SELF_BALANCE_CAR

> Factual inventory of the current code. Anything you add to the car gets a row
> here; if it isn't in the catalog, the app/website can't trust it.
>
> ✅ **SB-1 stub registry LIVE in source (2026-09-14; compile: 1,131,823 B = 86%)** —
> fleet-standard `ModeEntry`/`MODE_REGISTRY[9]` with `isStub` per mode; live set
> is **4WD4M + AUTO** (owner matrix 2026-09-15; legacy `BT` alias kept — was "BT + AUTO"
> before the R-17 fleet unification);
> `;CAP=STUB` announced on STATE for stub modes; failsafe/stub OLED frame = clean
> `COMING SOON`. R-4 NACK (`NACK;E=UNKNOWN_MODE;ARG=<token>`) live on unknown
> mode tokens. Device verification (flash + remote pair-matrix, SB-4) pending.

## 1. Module inventory

| Module | Files | Role | Notes |
|---|---|---|---|
| Entry point | `Genum_SELF_BALANCE_CAR.ino` | setup/loop, boot-restore (mode+speed), diagnostics ring buffer | all commands flow through `ModeManager::handleCommand()` |
| Config | `Config.h` | pins, `MIN_SPEED=100`/`MAX_SPEED=255`, `FAILSAFE_TIMEOUT_MS=3000`, `STATE_INTERVAL_MS=1500` (R-17 pronto sync, was 4000), `BT_PAIR_PIN` | single source of truth |
| Motors | `MotorControl.h`, `L298NControl.cpp` | L298N H-bridge, PWM | pins in §2 |
| BT | `CommInterface.h`, `BluetoothComm.h/.cpp` | SPP slave **`BALANCE BOT`** (`BT_DEVICE_NAME` in Config.h — fleet rename v1.2.2, was `CAR_ESP`), PIN `"1234"`, tolerant read, 2-min hard-restart watchdog | pure transport |
| Mode engine | `ModeManager.h/.cpp` | **`MODE_REGISTRY[9]`** (SB-1: token/display/capability flags = `usesSignedSpd`/`runsAutonomous`/`acceptsDrive`/`isStub`/`acceptsBtDrive`), command gating on accepted paths, failsafe (autonomous-aware), single status channel, OLED throttle | live modes **4WD4M + AUTO** (legacy `BT` alias); stubs refuse drive |
| Drive handlers | `4WD4M.h/.cpp`, `2WD1M.h/.cpp` | single-char drive (4WD4M) / signed `SPD±255`+`SERVO<0..180>` (2WD1M, stub on this car) | both registry-scoped |
| Auto/stab | `AutoControl.h/.cpp` | MPU6050, complementary filter, PID, `TEL;` telemetry, runtime PID tuning | AUTO mode |
| OLED | `OledDisplay.h`, `Oled_1_3.cpp` | 1.3" SH1106 128x64 (BLUETOOTH / 2WD1M / AUTONOMOUS dashboards, COMING SOON placeholders) | see `../storyboard.md` |
| Persistence | `ParamsStore.h/.cpp` | EEPROM/Preferences: PID params + boot-restore `mode`/`spd` (ns `botcfg`) | restore from `setup()`, never ctor |
| Diagnostics | `TeleLog.h/.cpp` | boot ring-buffer log | — |

## 2. Pin map

| Peripheral | Pin(s) | Constant |
|---|---|---|
| I2C (MPU6050 + OLED) | SDA 21 / SCL 22 | Config.h |
| L298N ENA | GPIO 25 | `PIN_ENA` |
| L298N IN1 / IN2 | GPIO 16 / 17 | `PIN_IN1/2` |
| L298N IN3 / IN4 | GPIO 18 / 19 | `PIN_IN3/4` |
| L298N ENB | GPIO 26 | `PIN_ENB` |
| Mode switch (INPUT_PULLUP) | GPIO 33 | `PIN_SWITCH` |
| IR obstacle | GPIO 34 | `PIN_IR` |

## 3. Mode registry (as implemented — SB-1; live set per owner matrix 2026-09-15 + R-17)

| Token | Display | sgn | auto | drive | stub | btDrive | Live? |
|---|---|---|---|---|---|---|---|
| `4WD4M` | `4WD4M` | – | – | ✅ | – | ✅ | **live** (legacy `BT` alias accepted) |
| `ESP_SER` | `SERVER` | – | – | – | ✅ | – | COMING SOON |
| `ESP_CLI` | `CLIENT` | – | – | – | ✅ | – | COMING SOON |
| `PATH` | `PATH` | – | ✅ | – | ✅ | – | COMING SOON |
| `OBS_US` | `OBSTACLE(US)` | – | ✅ | – | ✅ | – | COMING SOON |
| `OBS_IR` | `OBSTACLE(IR)` | – | ✅ | – | ✅ | – | COMING SOON |
| `MAN` | `MANUAL` | – | – | – | ✅ | – | COMING SOON |
| `AUTO` | `AUTONOMOUS` | – | ✅ | ✅ | – | ✅ | **live** |
| `2WD1M` | `2WD1M` | ✅ | – | – | ✅ | ✅ | COMING SOON |

Failsafe: command silence > `FAILSAFE_TIMEOUT_MS` (3000) stops the car; AUTO
(`runsAutonomous`) exempt from silence-stop while balancing.

## 4. Command protocol (as implemented)

Incoming (any transport → `ModeManager::handleCommand`):

| Command | Effect | Bounds |
|---|---|---|
| `F` `B` `L` `R` | drive — **only in `acceptsDrive` live modes (4WD4M, AUTO)**; rejected elsewhere (OLED "Cmd Ignored (mode)"), failsafe clock NOT reset | speed = current |
| `S` | stop — **always accepted, any mode** | — |
| `SPD<n>` / `#<n>` | set speed | clamped 100..255 |
| `SPD0` | safe-stop: stop, keep stored speed | — |
| `SERVO<n>` | 2WD1M steering (stub on this car) | 0..180, center 90 |
| `REQ_STATE` | reply `STATE;…` on same channel | — |
| bare token | mode select via registry (`4WD4M`,`ESP_SER`,`ESP_CLI`,`PATH`,`OBS_US`,`OBS_IR`,`MAN`,`AUTO`,`2WD1M`) | legacy `BT` alias accepted |
| unknown token | **`NACK;E=UNKNOWN_MODE;ARG=<token>` (R-4)** when connected | fleet protocol 2026-09-14 |
| `MODE_<TOKEN>` + aliases | web-page compatibility | F-20c |

Outgoing:
- `STATE;MODE=<token>;SPD=<n>;STATUS=<whitelisted word>[;CAP=STUB][;REPLY=]` — on
  mode change, `REQ_STATE`, and every `STATE_INTERVAL_MS` (1500 since R-17, was 4000).
  **SB-1:** `;CAP=STUB` only for registry-stub modes (so the remote/app mark
  COMING SOON from car truth).
- `TEL;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..;ANGLE:..` — AUTO telemetry, every
  `TELEMETRY_INTERVAL_MS`, consumed by the remote AUTO dashboard + app PID panel.

Status words (whitelist): `Forward` `Backward` `Left` `Right` `Stopped`
`Speed set`; everything else maps to `Stopped`.

## 5. Dependencies

| Dependency | Version/constraint | Source |
|---|---|---|
| esp32 Arduino core | 3.3.11 | guide F-23 |
| U8g2 | SH1106 | guide F-23 |
| MPU6050 (I2C `Wire`) | bundled | AutoControl |
| Partition scheme | default (sketch fits: 86%) — NO huge_app needed | guide F-23 |
| Last compile | ✅ **1,136,611 B (86%) / RAM 46,512 B (14%)** — **v1.2.5** (R-20 status dedupe + static link bars + R-20b compose/periodic split, status AND extras change-gate) — supersedes v1.2.4 (R-20 only), v1.2.3 + R-18 row-fit (1,136,495 B) and v1.2.2 + R-17 fleet unification (1,136,651 B). **CI-verified 2026-09-20** (`arduino/compile-sketches@v1`, fqbn `esp32:esp32:esp32`, core 3.3.11, run 35521047164) after the sketch-paths workflow fix. **Device flash/verify pending (owner queue; car owner-declared DONE & PERFECT — gate line is PASS/confirm)** | |
| Build verify | `arduino-cli compile --fqbn esp32:esp32:esp32`; owner flashes via Arduino IDE | guide F-19 |

## 6. Speed & timing constants

| Constant | Value | Meaning |
|---|---|---|
| `MIN_SPEED` / `MAX_SPEED` | 100 / 255 | PWM-mapped range (fleet 100–255 standard) |
| `FAILSAFE_TIMEOUT_MS` | 3000 | stop after silence (AUTO exempt) |
| `STATE_INTERVAL_MS` | 1500 | periodic `STATE;` broadcast (R-17 pronto sync; was 4000) |
| `MODE_SPEED_SAVE_DEBOUNCE_MS` | 1000 | boot-state persist debounce |
| `BT_PAIR_PIN` | `"1234"` | pairing PIN (also on remote) |

## 7. Persistence keys (ParamsStore / Preferences ns `botcfg`)

| Key | Meaning |
|---|---|
| `kp`/`ki`/`kd` | PID gains (AUTO) |
| `off` + magic | IMU offset + initialized marker |
| `mode` / `spd` | boot-restore mode + speed |