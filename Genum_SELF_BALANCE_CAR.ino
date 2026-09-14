#include "Config.h"
#include "MotorControl.h"
#include "CommInterface.h"
#include "BluetoothComm.h"
#include "OledDisplay.h"
#include "ModeManager.h"
#include "AutoControl.h"
#include "TeleLog.h"
#include <Arduino.h>
#include <Wire.h>
#include <esp_system.h>
#include "esp_task_wdt.h"

L298NControl motor;
BluetoothComm btComm;
Oled_1_3 oled;
ModeManager modeManager(&motor, &btComm, &oled);

static ModeManager::Mode lastMode = ModeManager::Mode::BT;

// Define default I2C pins for MPU6050 (ESP32 defaults)
#ifndef MPU6050_SDA_PIN
#define MPU6050_SDA_PIN 21
#endif
#ifndef MPU6050_SCL_PIN
#define MPU6050_SCL_PIN 22
#endif

// Optional: configure if you wired a voltage divider to an ADC pin to monitor battery/supply
// Define VOLTAGE_MONITOR_PIN to an ADC-capable pin and set thresholds in volts.
// If you don't wire this, leave undefined and code will skip voltage checks.
// #define VOLTAGE_MONITOR_PIN 35
static constexpr float VOLTAGE_CRITICAL_V = 4.8f; // critical 5V rail threshold (tune to your regulator)
static constexpr unsigned long BT_HARD_RESTART_MS = 120000; // 2 minutes hard restart window

// Soft BT watchdog state
static unsigned long btLastConnectedOkMs = 0;

// -----------------------------
// Setup
// -----------------------------
void setup() {
  Serial.begin(115200);
  delay(50);

  esp_task_wdt_config_t wdt_cfg;
  memset(&wdt_cfg, 0, sizeof(wdt_cfg));
  wdt_cfg.timeout_ms = 5000;
  esp_err_t wdt_res = esp_task_wdt_init(&wdt_cfg);
  if (wdt_res != ESP_OK && wdt_res != ESP_ERR_INVALID_STATE) {
    Serial.printf("WDT init failed: %d\n", (int)wdt_res);
  } else {
    esp_task_wdt_add(NULL);
  }

  tele_init();
  esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("Reset reason: %d\n", (int)rr);
  if (rr != ESP_RST_POWERON && rr != ESP_RST_EXT) {
    delay(20);
    tele_dumpRecent();
  }

  motor.begin();
  btComm.begin();
  oled.begin();

  pinMode(SWITCH_PIN, INPUT_PULLUP);

  // Boot into the last persisted mode (mode + speed restored in the
  // ModeManager constructor); the remote re-syncs via REQ_STATE on connect.
  modeManager.applyBootState();
  lastMode = modeManager.getMode();
  modeManager.setAuxComm(&btComm);
  modeManager.setComm(&btComm);

  Serial.print("Bluetooth address (from module): ");
  Serial.println(btComm.getAddressString());

  Wire.begin(MPU6050_SDA_PIN, MPU6050_SCL_PIN);

  if (modeManager.getAutoControl()) {
    bool ok = modeManager.getAutoControl()->beginSensors(Wire);
    Serial.print("MPU6050 init: ");
    Serial.println(ok ? "OK" : "FAILED");
  }
}

// -----------------------------
// Debounce function (fixed: update lastReading only once per loop)
// -----------------------------
static bool checkSwitchPressed() {
  static int lastReading = HIGH;
  static int stableState = HIGH;
  static unsigned long lastDebounce = 0;

  int reading = digitalRead(SWITCH_PIN);

  if (reading != lastReading) {
    lastDebounce = millis();
  }

  if ((millis() - lastDebounce) > SWITCH_DEBOUNCE_MS) {
    if (reading != stableState) {
      stableState = reading;
      if (stableState == LOW) {
        Serial.println("Switch pressed!");
        lastReading = reading;
        return true;
      }
    }
  }

  lastReading = reading;
  return false;
}

// -----------------------------
// Helper: update OLED extra info with PID gains and offset when entering AUTO
// -----------------------------
static void updateOledExtraForAuto() {
  AutoControl* ac = modeManager.getAutoControl();
  if (!ac) {
    modeManager.setExtraInfo("");
    return;
  }

  float kp = 0.0f, ki = 0.0f, kd = 0.0f;
  ac->getPIDGains(kp, ki, kd);
  float off = ac->getImuOffset();

  char extra[EXTRA_INFO_LEN];
  snprintf(extra, sizeof(extra), "Kp=%.2f Ki=%.2f Kd=%.2f OFF=%.2f", kp, ki, kd, off);
  modeManager.setExtraInfo(extra);

  char status[STATUS_TEXT_LEN];
  modeManager.getStatusText(status, sizeof(status));
  oled.draw(status, modeManager.getSpeed(), modeManager.isConnectedNowPublic(), modeManager.getModeString(), extra);
}

// -----------------------------
// Supply and BT watchdog (uses btComm.restart())
// -----------------------------
void maybeCheckSupplyAndBTWatchdog() {
#ifdef VOLTAGE_MONITOR_PIN
  int raw = analogRead(VOLTAGE_MONITOR_PIN);
  float measuredV = (raw / 4095.0f) * 3.3f * 2.0f; // adjust for your divider
  if (measuredV < VOLTAGE_CRITICAL_V) {
    Serial.printf("[POWER] Low V=%.2fV — stopping motors\n", measuredV);
    motor.drive(Action::STOP, 0);
    if (modeManager.getAutoControl()) modeManager.getAutoControl()->resetFall();
    delay(50);
  }
#endif

  if (!btComm.connected()) {
    if (btLastConnectedOkMs == 0) btLastConnectedOkMs = millis();
    else {
      if (millis() - btLastConnectedOkMs > BT_HARD_RESTART_MS) {
        Serial.println("[BT-WD] Hard restart of BT via btComm due to prolonged disconnect");
        btComm.restart();
        btLastConnectedOkMs = millis();
      }
    }
  } else {
    btLastConnectedOkMs = 0;
  }
}

// -----------------------------
// Main loop
// -----------------------------
void loop() {
  esp_task_wdt_reset();

  static unsigned long lastDiagMs = 0;
  if (millis() - lastDiagMs > DIAG_INTERVAL_MS) {
    lastDiagMs = millis();
    Serial.printf("[DIAG] FreeHeap=%d Mode=%s Speed=%d\n",
                  ESP.getFreeHeap(), modeManager.getModeString(), modeManager.getSpeed());
  }

  if (checkSwitchPressed()) {
    modeManager.cycleMode();
    Serial.print("Mode changed to: ");
    Serial.println(modeManager.getModeString());
  }

  modeManager.run();

  ModeManager::Mode current = modeManager.getMode();
  if (current != lastMode) {
    modeManager.setComm(&btComm);

    if (current == ModeManager::Mode::AUTO) {
      updateOledExtraForAuto();
    } else {
      modeManager.setExtraInfo("");
      char status[STATUS_TEXT_LEN];
      modeManager.getStatusText(status, sizeof(status));
      oled.draw(status, modeManager.getSpeed(), modeManager.isConnectedNowPublic(), modeManager.getModeString(), "");
    }

    lastMode = current;
  }

  maybeCheckSupplyAndBTWatchdog();

  if (ESP.getFreeHeap() < HEAP_CRITICAL_BYTES) {
    Serial.printf("[EMERGENCY] Low heap %d — stopping motors\n", ESP.getFreeHeap());
    motor.drive(Action::STOP, 0);
    if (modeManager.getAutoControl()) modeManager.getAutoControl()->resetFall();
    delay(50);
  }

  yield();
}
