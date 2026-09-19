#pragma once

#include <Arduino.h>
#include <cstddef>
#include <cstdint>

// -----------------------------
// Project Metadata
// -----------------------------
static constexpr const char* FW_NAME = "Self Balancing Bot";
static constexpr const char* FW_VERSION = "1.2.5";  // R-20b: change-gated periodic OLED redraw (status AND extras) — kills the 80 ms unconditional frame + AUTO flicker
static constexpr const char* FW_VENDOR = "GENUM SOLUTIONS PVT. LTD.";

// -----------------------------
// Bluetooth Configuration
// -----------------------------
// R-17 fleet unification: advertised BT name = FW_NAME upper-cased, matching
// the WIRELESS CAR convention — the same default remote + app pair with
// every GENUM car and the pairing list reads as one product family.
static constexpr const char* BT_DEVICE_NAME = "BALANCE BOT";
static constexpr unsigned long BT_READ_TIMEOUT_MS = 200;
// Fixed pairing PIN for classic BT SPP. The remote connects with ESP_SPP_SEC_NONE,
// but keeping a PIN lets the library auto-answer legacy pairing requests (e.g. from
// a phone) instead of replying with an empty PIN. Must match the remote's BT_PAIR_PIN.
static constexpr const char* BT_PAIR_PIN = "1234";
static constexpr uint8_t BT_PAIR_PIN_LEN = 4;

// -----------------------------
// Motor Driver Selection
// -----------------------------
#define L298N 1
#define MOTOR_DRIVER L298N

// -----------------------------
// PWM / Motor Control
// -----------------------------
static constexpr int PWM_RESOLUTION = 10;
static constexpr int PWM_FREQ = 4000;

static constexpr int MIN_SPEED = 100;
static constexpr int MAX_SPEED = 255;

static constexpr float MOTOR_BASE_FRAC = 0.06f;
static constexpr int MAX_SOFT_DUTY_PERCENT = 70;

static constexpr uint32_t MOTOR_RAMP_DIVISOR = 8;
static constexpr uint32_t MOTOR_MAX_STEP_DIVISOR = 4;

// -----------------------------
// Switch / Input
// -----------------------------
static constexpr int SWITCH_PIN = 33;
static constexpr unsigned long SWITCH_DEBOUNCE_MS = 50;

// -----------------------------
// OLED / UI Timing
// -----------------------------
static constexpr unsigned long OLED_MIN_INTERVAL_MS = 80;
static constexpr unsigned long OLED_MOVE_INTERVAL_MS = 80;

// -----------------------------
// Failsafe / Diagnostics
// -----------------------------
static constexpr unsigned long FAILSAFE_TIMEOUT_MS = 3000;
static constexpr unsigned long DIAG_INTERVAL_MS = 2000;
static constexpr int HEAP_CRITICAL_BYTES = 4000;

// -----------------------------
// State Broadcast (remote sync)
// -----------------------------
// Periodically announce authoritative state (STATE;MODE=..;SPD=..) so the
// remote keeps its mode/speed mirror fresh (must stay below TELEMETRY_FRESH_MS).
// R-17 fleet pronto sync (mirrors Genum_WIRELESS_CAR v1.8.0): 1.5 s keeps
// remote + app mirrors fresh; event paths still send STATE immediately.
static constexpr unsigned long STATE_INTERVAL_MS = 1500;

// -----------------------------
// AUTO Control / PID
// -----------------------------
static constexpr float AUTO_FILTER_ALPHA = 0.95f;
static constexpr float AUTO_TILT_LIMIT_DEG = 60.0f;
static constexpr float AUTO_MAX_SCALE = 1.0f;
static constexpr float AUTO_SOFT_ACCEL = 0.0f;
static constexpr int INTEGRAL_LIMIT = 100;
static constexpr unsigned long AUTO_PERSIST_INTERVAL_MS = 5000;
static constexpr unsigned long TELEMETRY_INTERVAL_MS = 250;

// -----------------------------
// Buffer Sizes
// -----------------------------
static constexpr std::size_t STATUS_TEXT_LEN = 64;
static constexpr std::size_t EXTRA_INFO_LEN = 64;
