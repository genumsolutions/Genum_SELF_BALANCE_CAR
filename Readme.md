# Self Balance Bot

A modular ESP32 two-wheeled self‑balancing robot using an MPU6050 IMU, PID control, Bluetooth command/telemetry, and an SH1106 OLED. This README is a single, complete reference for building, running, testing, and extending the project.

## Build Metadata

| Item        | Value                                                      |
|-------------|------------------------------------------------------------|
| Board       | ESP32 Dev Module (`esp32:esp32:esp32`, Arduino core 3.3.11)|
| Language    | Arduino C++ (sketch + `.h`/`.cpp` modules)                 |
| Libraries   | U8g2 (SH1106 OLED); BluetoothSerial + Preferences (ESP32 core); MPU6050 (I2C, `Wire`) |
| Last build  | 1,132,863 B flash (86%), 46,448 B RAM — compiles clean           |
| Build tool  | `arduino-cli compile --fqbn esp32:esp32:esp32`             |
| Bluetooth   | Classic SPP slave (`ESP_SPP_SEC_NONE`), pairing PIN `"1234"` (`BT_PAIR_PIN` in `Config.h`) |

## Changelog

- **2026-09-17 — device-round-6 (SB-13, v1.2.1, unreleased):** the boot/company
  greeting in `Oled_1_3::begin()` is aligned to the hand-held remote's style — a full
  frame with an inverted box carrying the product name (autofit 6x13B → 5x8), the
  version at `y=46` and `FW_VENDOR` at `y=57`, held 1400 ms. Matches the wireless car
  and 2WD1M car splashes. No drive/balance/registry/protocol changes.
  Compile: **1,132,863 B (86%) / RAM 46,448 B.**

- **2026-09-16 — device-round-4 (SB-12, v1.2.0, unreleased):** FW_NAME →
  `Self Balancing Bot` (round-4 human set; splash + OLED H1 take the new name);
  the OLED H1 renderer gains the 5x8 width fallback (H2-style) so a longer name
  can never overrun the usable width. No drive/mode/registry/protocol changes.
- **2026-09-15 — device-round-3 (SB-9/SB-10/SB-11):** 4WD4M/2WD1M dashboard body
  shifted **one grid row up** (Status/Speed/BT on rows 0..2, owner report "bring them
  up"); `Config.h` gains fleet metadata (`FW_NAME "Self Balance Car"`,
  `FW_VERSION 1.1.0`, `FW_VENDOR "GENUM SOLUTIONS PVT. LTD."`); boot splash now shows
  name + version + vendor (mirrors the remote greeting) and the OLED H1 renders the
  project name from metadata; WIP mark is now `WORK IN PROGRESS`, single-line, via the
  fleet font cascade. No drive/mode/registry/protocol changes.
- **2026-09-15 — allow-all/mark (owner decision):** all 9 tokens are selectable from
  any controller; the car accepts every mode and renders its own frame. Live modes:
  **4WD4M** (BT-drive wire token; legacy `BT` alias kept) + **AUTO**; the other 7
  show a named `COMING SOON` frame and refuse drive (mode selection never rejected).
  `sendState()` now broadcasts **`CAPS;4WD4M:LIVE;…;2WD1M:CS`** on connect + mode
  change (replaces `CAP=STUB`). Compile: **1,132,383 B (86%) — clean.**
- **2026-09-14 — SB-1 (stub registry) + R-4 NACK:** the mode set is now a
  registry (`ModeEntry`/`MODE_REGISTRY` in `ModeManager.h`); `modeToCommandToken`
  /`modeToString` are registry-driven and `sendState()` appends `;CAP=STUB` for
  stub modes. Drive + `SPD<n>`/`#<n>` gating moved to accepted-command paths;
  failsafe refresh happens only on accepted commands; the failsafe/stub OLED
  frame is a clean `COMING SOON`. Live modes: **BT + AUTO**. Unknown mode
  tokens now reply `NACK;E=UNKNOWN_MODE;ARG=<token>` when connected (fleet
  protocol, remote R-4). Wire token for BT drive stays **`BT`** (this car has
  no 4WD mode — X-8 renamed only the 4WD car's token to `4WD4M`). Compile:
  **1,131,823 B (86%) — clean.**
- **2026-08-11/12 — Bluetooth + state fixes:**
  - `BluetoothComm::begin()` now calls `SerialBT.setPin("1234", 4)` so the
    non-secure SPP server can answer the remote's pairing PIN request.
  - `BluetoothComm::connected()` is now a pure status query (edge print only) —
    it no longer tears down and re-initializes the whole BT stack every
    2 s→30 s while disconnected (that left the car invisible/wedged during
    remote connect attempts and could make the ESP32 BT driver refuse re-init).
  - `BluetoothComm::restart()` is throttled to 1/60 s and falls back to
    `ESP.restart()` if re-init fails; it is only called from the 2-minute BT
    watchdog in the main sketch (`maybeCheckSupplyAndBTWatchdog`,
    `BT_HARD_RESTART_MS`).
  - Boot restore of **mode + speed**: `ParamsStore::loadBootState()`/
    `applyBootState()` restore the last mode and speed at startup (NVS-ready
    timing — restore happens in `setup()`, never in the global constructor).
    `ModeManager::setMode()` never resets the speed; `SPD<n>` clamps 100..255.
  - `STATE;MODE=..;SPD=..` broadcast every `STATE_INTERVAL_MS`, on mode change
    and on `REQ_STATE`; AUTO telemetry `TEL;Kp:..;Ki:..;Kd:..;OUT:..;OFF:..;ANGLE:..`
    every `TELEMETRY_INTERVAL_MS` (both unchanged, listed for reference).

---

## Overview

**Purpose**  
This project demonstrates a compact, robust self‑balancing robot platform with:

- **Autonomous balancing** using MPU6050 + complementary filter.
- **PID tuning** at runtime with persistent storage.
- **Partial telemetry updates** via Bluetooth tokens (`Kp=`, `Ki=`, `Kd=`, `OFF=`, `OUT=`).
- **Legacy command support** (`PID:...`, `CAL:OFFSET`, `GET:PID`).
- **OLED UI** for status and telemetry.
- **Failsafe** motor stop on communication loss.
- **Single persistence layer** (`ParamsStore`) for EEPROM/Preferences.

**Design goals**

- Minimal, targeted changes to existing code.
- Centralized persistence and safe defaults.
- Nonblocking main loop and defensive input validation.
- Backwards compatibility with legacy remote clients.

---

## Hardware Setup

**Required components**

- ESP32 development board (any common dev board)
- L298N H-bridge (or compatible motor driver)
- Two DC motors (matched to driver and battery)
- MPU6050 IMU (I2C)
- 1.3" SH1106 OLED (I2C)
- Pushbutton for mode switching
- Optional: IR or ultrasonic obstacle sensors
- Battery pack sized for motor stall current

**Default pin mapping** (change in `Config.h` if needed)

- **I2C (MPU6050 + OLED)**: SDA = `21`, SCL = `22`
- **Motor driver**:
  - ENA = `25`
  - IN1 = `16`
  - IN2 = `17`
  - IN3 = `18`
  - IN4 = `19`
  - ENB = `26`
- **Mode switch**: `33`
- **IR obstacle**: `34`

**Power and wiring tips**

- Share common ground between ESP32 and motor battery.
- Use decoupling capacitors near motor driver supply pins.
- If motors cause noise, add ferrite beads or RC snubbers.
- Verify EN pins are PWM-capable on your ESP32 board.

---

## Software Structure

**Top-level modules**

| File or Module | Purpose |
|---|---|
| `main.ino` | Application entry, wiring, loop orchestration |
| `Config.h` | Project constants and macros (incl. `MOTOR_DRIVER L298N`) |
| `MotorControl.h` / `L298NControl.cpp` | Motor abstraction and L298N implementation |
| `CommInterface.h` / `BluetoothComm.*` | Communication abstraction and Bluetooth implementation |
| `OledDisplay.h` / `Oled_1_3.*` | OLED UI and drawing logic |
| `AutoControl.h` / `AutoControl.cpp` | IMU handling, complementary filter, PID, persistence calls |
| `ModeManager.h` / `ModeManager.cpp` | Command parsing, mode switching, telemetry builder, STATE broadcast |
| `ParamsStore.h` / `ParamsStore.cpp` | Centralized persistence (EEPROM/Preferences) |
| `4WD4M.h` / `4WD4M.cpp` | Legacy single-char drive commands (BT mode) |
| `2WD1M.h` / `2WD1M.cpp` | Signed SPD + SERVO drive handler (2WD1M mode) |
| `TeleLog.h` / `TeleLog.cpp` | Ring-buffer diagnostics on boot |


**Modes**

| Car mode | Display string | Remote token | Purpose |
|---|---|---|---|
| `BT` | `BLUETOOTH` | `BT` | Classic Bluetooth drive (F/B/L/R/S, `SPD<n>`) |
| `SERVER` | `SERVER` | `ESP_SER` | ESP32 web server (not implemented) |
| `CLIENT` | `CLIENT` | `ESP_CLI` | ESP32 web client (not implemented) |
| `PATH` | `PATH` | `PATH` | Path following (not implemented) |
| `OBS_US` | `OBSTACLE(US)` | `OBS_US` | Ultrasonic obstacle avoidance (not implemented) |
| `OBS_IR` | `OBSTACLE(IR)` | `OBS_IR` | IR obstacle avoidance (not implemented) |
| `MANUAL` | `MANUAL` | `MAN` | Manual control (not implemented) |
| `AUTO` | `AUTONOMOUS` | `AUTO` | Self-balancing via MPU6050 + PID |
| `M2WD1M` | `2WD1M` | `2WD1M` | Remote joystick drive (signed `SPD<n>` + `SERVO<n>`) |


**Persistence**   

- `ParamsStore` is the single owner of EEPROM/Preferences.
- Stored fields: **kp**, **ki**, **kd**, **off**, plus a **magic** marker, and
  the boot-restore keys **mode** (`"mode"`) and **speed** (`"spd"`).
- `AutoControl` loads persisted params at construction and saves on `setPID()`, `setImuOffset()`, and `calibrateImuOffset()`.
- `loadBootState()`/`saveBootState()` restore/save the last mode and speed
  (`ModeManager`); restore runs from `setup()` (NVS is not ready in the global
  constructor on ESP32).
- Bluetooth pairing PIN: `"1234"` (`BT_PAIR_PIN` / `BT_PAIR_PIN_LEN` in
  `Config.h`), set on the SPP server via `SerialBT.setPin()` in
  `BluetoothComm::begin()`.

**Command formats**

- **Partial tokens** (case-insensitive, can be combined):  
  - `Kp=12.3`  
  - `Ki=0.5`  
  - `Kd=3.1`  
  - `OFF=0.75`  
  - `OUT=050` (runtime only)
- **Legacy full command**:  
  - `PID:12.3,0.5,3.1` or `PID:KP=12.3,KI=0.5,KD=3.1`
- **Calibration**: `CAL:OFFSET`
- **Query**: `GET:PID`
- **Mode**: `MODE_AUTO`, `MODE_BT`, `MODE_PATH`, `2WD1M`, etc.
- **Speed**: `SPD120` or `#120` (legacy)
- **2WD1M drive** (mode `2WD1M` only):  
  - `SPD<±255>` — signed speed, positive = forward, `0` = stop  
  - `SERVO<0..180>` — steering, center `90`; deviation maps to LEFT/RIGHT on the differential car
- **State request**: `REQ_STATE` → car replies with `STATE;...` (see below)

**Outgoing telemetry**

- **STATE broadcast** (every `STATE_INTERVAL_MS`, on mode change, and on `REQ_STATE`):  
  `STATE;MODE=BT;SPD=170;STATUS=Mode: BT` — canonical tokens match the remote's `MODE_CMDS[]`.
- **AUTO telemetry** (every `TELEMETRY_INTERVAL_MS` in AUTO mode):  
  `TEL;Kp:12.30;Ki:0.50;Kd:3.10;OUT:050;OFF:+0.75;ANGLE:+12.34`
  Fields:
  - `Kp` / `Ki` / `Kd` — current PID gains
  - `OUT` — PID output percent (0..100)
  - `OFF` — IMU pitch offset (degrees)
  - `ANGLE` — live tilt angle (degrees)

---

## OLED Screens (Storyboard)

See [`storyboard.md`](./storyboard.md) for the full screen-by-screen
storyboard (splash, BLUETOOTH / 2WD1M / AUTONOMOUS views, placeholders, and
boot-restore behavior). In short:

- Header is always `SELF BALANCING BOT` (FW_NAME metadata, H1) + `Mode : <name>`.
- BLUETOOTH and 2WD1M share the same dashboard layout (`Status`, `Speed`,
  and a third row) — the third row shows the **steer** angle in 2WD1M and the
  **BT connection** state in BLUETOOTH.
- AUTONOMOUS shows PID gains, tilt angle, speed, and output; the status line
  is replaced by the live tilt angle.
- Other modes show `COMING SOON...`.

---

## Build and Flash

**Dependencies**

- Arduino core for ESP32
- `U8g2` library (OLED)
- `BluetoothSerial` (ESP32 core)
- No extra EEPROM library for ESP32 (uses `Preferences`); fallback to `EEPROM` for non-ESP32.

**Arduino IDE**

1. Install ESP32 board support.
2. Install `U8g2` via Library Manager.
3. Open project folder and upload to ESP32.
4. Serial Monitor: `115200` baud.

**PlatformIO**

Use a `platformio.ini` similar to:
```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
lib_deps = olikraus/U8g2@^2.28.12
build_flags = -DMOTOR_DRIVER=L298N

