// L298NControl.cpp
#include "MotorControl.h"
#include "Config.h"
#include <Arduino.h>
#include "driver/ledc.h"
#include <stdint.h>
#include "esp_task_wdt.h"

#if MOTOR_DRIVER == L298N

static constexpr int PIN_ENA = 25;
static constexpr int PIN_IN1 = 16;
static constexpr int PIN_IN2 = 17;
static constexpr int PIN_IN3 = 18;
static constexpr int PIN_IN4 = 19;
static constexpr int PIN_ENB = 26;

static const ledc_mode_t MODE = LEDC_HIGH_SPEED_MODE;
static const ledc_timer_t TIMER = LEDC_TIMER_0;
static const ledc_channel_t CH_A = LEDC_CHANNEL_0;
static const ledc_channel_t CH_B = LEDC_CHANNEL_1;

static uint32_t currentDutyA = 0;
static uint32_t currentDutyB = 0;

uint32_t L298NControl::mapSpeedToDuty(uint16_t speed) const {
  const uint32_t maxDuty = (1u << PWM_RESOLUTION) - 1u;
  uint32_t s = speed;
  if (s < static_cast<uint32_t>(MIN_SPEED)) s = static_cast<uint32_t>(MIN_SPEED);
  if (s > static_cast<uint32_t>(MAX_SPEED)) s = static_cast<uint32_t>(MAX_SPEED);

  const float BASE_FRAC = MOTOR_BASE_FRAC;
  uint32_t baseDuty = (uint32_t)(BASE_FRAC * (float)maxDuty);

  uint32_t rangeSpeed = static_cast<uint32_t>(MAX_SPEED - MIN_SPEED);
  uint32_t rel = (rangeSpeed == 0) ? 0 : (s - static_cast<uint32_t>(MIN_SPEED));
  float frac = (rangeSpeed == 0) ? 0.0f : ((float)rel / (float)rangeSpeed);
  uint32_t duty = baseDuty + (uint32_t)(frac * (float)(maxDuty - baseDuty));

  if (duty > maxDuty) duty = maxDuty;

  uint32_t softCap = (uint32_t)((MAX_SOFT_DUTY_PERCENT / 100.0f) * (float)maxDuty);
  if (duty > softCap) duty = softCap;

  return duty;
}

// Immediate apply (ramp removed to avoid audible and to use PWM directly)
void L298NControl::applyDutyImmediate(uint32_t targetDuty) {
  const uint32_t maxDuty = (1u << PWM_RESOLUTION) - 1u;
  uint32_t softCap = (uint32_t)((MAX_SOFT_DUTY_PERCENT / 100.0f) * (float)maxDuty);
  if (targetDuty > softCap) targetDuty = softCap;

  // Only update hardware if duty changed to reduce SPI/driver load and Serial spam
  if (currentDutyA != targetDuty || currentDutyB != targetDuty) {
    currentDutyA = targetDuty;
    currentDutyB = targetDuty;

    ledc_set_duty(MODE, CH_A, currentDutyA); ledc_update_duty(MODE, CH_A);
    ledc_set_duty(MODE, CH_B, currentDutyB); ledc_update_duty(MODE, CH_B);

    static unsigned long lastPrint = 0;
    unsigned long now = millis();
    if (now - lastPrint > 200) { // throttle prints
      Serial.printf("[MOTOR][IMMEDIATE] Duty=%u\n", targetDuty);
      lastPrint = now;
    }
  }

  esp_task_wdt_reset();
  yield();
}

bool L298NControl::begin() {
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);

  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);

  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_ENB, OUTPUT);

  ledc_timer_config_t timer = {
    .speed_mode       = MODE,
    .duty_resolution  = static_cast<ledc_timer_bit_t>(PWM_RESOLUTION),
    .timer_num        = TIMER,
    .freq_hz          = PWM_FREQ,
    .clk_cfg          = LEDC_AUTO_CLK
  };
  ledc_timer_config(&timer);

  ledc_channel_config_t chA = {
    .gpio_num   = PIN_ENA,
    .speed_mode = MODE,
    .channel    = CH_A,
    .intr_type  = LEDC_INTR_DISABLE,
    .timer_sel  = TIMER,
    .duty       = 0,
    .hpoint     = 0
  };
  ledc_channel_config(&chA);

  ledc_channel_config_t chB = {
    .gpio_num   = PIN_ENB,
    .speed_mode = MODE,
    .channel    = CH_B,
    .intr_type  = LEDC_INTR_DISABLE,
    .timer_sel  = TIMER,
    .duty       = 0,
    .hpoint     = 0
  };
  ledc_channel_config(&chB);

  ledc_set_duty(MODE, CH_A, 0); ledc_update_duty(MODE, CH_A);
  ledc_set_duty(MODE, CH_B, 0); ledc_update_duty(MODE, CH_B);
  currentDutyA = 0;
  currentDutyB = 0;

  delay(5);
  Serial.println("[MOTOR] Motor driver initialized");
  return true;
}

void L298NControl::drive(Action action, uint16_t speed) {
  if (speed < static_cast<uint16_t>(MIN_SPEED)) speed = static_cast<uint16_t>(MIN_SPEED);
  if (speed > static_cast<uint16_t>(MAX_SPEED)) speed = static_cast<uint16_t>(MAX_SPEED);

  uint32_t duty = mapSpeedToDuty(speed);

  // Throttle drive prints to avoid flooding Serial under heavy use
  static unsigned long lastDrivePrint = 0;
  unsigned long now = millis();
  if (now - lastDrivePrint > 200) {
    Serial.printf("[MOTOR][DRIVE] Action=%d Speed=%u Duty=%u\n", static_cast<int>(action), speed, duty);
    lastDrivePrint = now;
  }

  switch (action) {
    case Action::FORWARD:
      digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, HIGH);
      digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, HIGH);
      applyDutyImmediate(duty);
      break;
    case Action::BACKWARD:
      digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
      applyDutyImmediate(duty);
      break;
    case Action::LEFT:
      digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, LOW);  digitalWrite(PIN_IN4, HIGH);
      applyDutyImmediate(duty);
      break;
    case Action::RIGHT:
      digitalWrite(PIN_IN1, LOW);  digitalWrite(PIN_IN2, HIGH);
      digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
      applyDutyImmediate(duty);
      break;
    case Action::STOP:
    default:
      digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
      currentDutyA = 0;
      currentDutyB = 0;
      applyDutyImmediate(0);
      break;
  }
}

void L298NControl::setSpeed(uint16_t speed) {
  if (speed < static_cast<uint16_t>(MIN_SPEED)) speed = static_cast<uint16_t>(MIN_SPEED);
  if (speed > static_cast<uint16_t>(MAX_SPEED)) speed = static_cast<uint16_t>(MAX_SPEED);
  uint32_t duty = mapSpeedToDuty(speed);
  applyDutyImmediate(duty);
}

void L298NControl::autoDrive(AutoAction action, uint16_t speed) {
  uint32_t duty = mapSpeedToDuty(speed);
  switch (action) {
    case AutoAction::AUTO_FORWARD:
      digitalWrite(PIN_IN1, LOW);  digitalWrite(PIN_IN2, HIGH);
      digitalWrite(PIN_IN3, LOW);  digitalWrite(PIN_IN4, HIGH);
      applyDutyImmediate(duty);
      break;

    case AutoAction::AUTO_BACKWARD:
      digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
      applyDutyImmediate(duty);
      break;

    case AutoAction::AUTO_TURN_LEFT:
      digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, LOW);  digitalWrite(PIN_IN4, HIGH);
      applyDutyImmediate(duty);
      break;

    case AutoAction::AUTO_TURN_RIGHT:
      digitalWrite(PIN_IN1, LOW);  digitalWrite(PIN_IN2, HIGH);
      digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
      applyDutyImmediate(duty);
      break;

    default:
      digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
      digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
      currentDutyA = 0;
      currentDutyB = 0;
      applyDutyImmediate(0);
      break;
  }
}

#endif // MOTOR_DRIVER == L298N
