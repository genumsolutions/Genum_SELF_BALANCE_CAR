#pragma once
#include "Config.h"
#include <Arduino.h>
#include <stdint.h>

enum class Action : uint8_t { STOP = 0, FORWARD, BACKWARD, LEFT, RIGHT };

// Autonomous helper actions (keeps manual and auto paths separate)
enum class AutoAction : uint8_t {
  AUTO_FORWARD = 10,
  AUTO_BACKWARD,
  AUTO_TURN_LEFT,
  AUTO_TURN_RIGHT
};

class MotorControl {
public:
  virtual bool begin() = 0;
  virtual void drive(Action action, uint16_t speed) = 0;
  virtual ~MotorControl() = default;

  virtual void autoDrive(AutoAction action, uint16_t speed) {
    switch (action) {
      case AutoAction::AUTO_FORWARD: drive(Action::FORWARD, speed); break;
      case AutoAction::AUTO_BACKWARD: drive(Action::BACKWARD, speed); break;
      case AutoAction::AUTO_TURN_LEFT: drive(Action::LEFT, speed); break;
      case AutoAction::AUTO_TURN_RIGHT: drive(Action::RIGHT, speed); break;
      default: drive(Action::STOP, 0); break;
    }
  }
};

#if MOTOR_DRIVER == L298N
class L298NControl : public MotorControl {
public:
  L298NControl() = default;
  ~L298NControl() override = default;

  bool begin() override;
  void drive(Action action, uint16_t speed) override;

  void setSpeed(uint16_t speed);
  void autoDrive(AutoAction action, uint16_t speed) override;

private:
  uint32_t mapSpeedToDuty(uint16_t speed) const;
  void applyDutyWithRamp(uint32_t targetDuty);
  void applyDutyImmediate(uint32_t targetDuty);
};
#endif
