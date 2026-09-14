// 2WD1M.cpp
// Signed SPD + SERVO drive handler for the remote's 2WD1M mode.
// Maps servo deviation (center 90) to LEFT/RIGHT on the differential car.

#include "2WD1M.h"
#include "ModeManager.h"
#include "Config.h"
#include <string.h>
#include <stdlib.h>

void TwoWD1M::reset() {
  speed_ = 0;
  servo_ = 90;
}

bool TwoWD1M::handleCommand(const char* cmdBuf, MotorControl* motor, uint16_t &speed, ModeManager* modeMgr) {
  if (!cmdBuf || cmdBuf[0] == '\0') return false;

  // Signed speed: SPD-255 .. SPD255 (0 = stop)
  if (strncasecmp(cmdBuf, "SPD", 3) == 0) {
    int val = atoi(cmdBuf + 3);
    if (val < -255) val = -255;
    if (val > 255) val = 255;
    speed_ = static_cast<int16_t>(val);
    if (speed_ != 0) {
      speed = static_cast<uint16_t>(abs(speed_));  // expose magnitude for OLED
    }
    applyDrive(motor, modeMgr);
    return true;
  }

  // Servo steering: SERVO0 .. SERVO180 (center 90)
  if (strncasecmp(cmdBuf, "SERVO", 5) == 0) {
    int val = atoi(cmdBuf + 5);
    if (val < 0) val = 0;
    if (val > 180) val = 180;
    servo_ = val;
    applyDrive(motor, modeMgr);
    return true;
  }

  return false;
}

void TwoWD1M::applyDrive(MotorControl* motor, ModeManager* modeMgr) const {
  if (!motor) return;

  const int steerDeadband = 12;  // servo deadband around center 90
  const int deviation = servo_ - 90;

  if (speed_ == 0) {
    motor->drive(Action::STOP, 0);
    if (modeMgr) modeMgr->setStatusText("Stopped");
    return;
  }

  uint16_t mag = static_cast<uint16_t>(abs(speed_));
  if (mag < static_cast<uint16_t>(MIN_SPEED)) mag = MIN_SPEED;
  if (mag > static_cast<uint16_t>(MAX_SPEED)) mag = MAX_SPEED;

  Action action;
  const char* statusText;
  if (deviation > steerDeadband)      { action = Action::RIGHT;    statusText = "Right"; }
  else if (deviation < -steerDeadband){ action = Action::LEFT;     statusText = "Left"; }
  else if (speed_ > 0)                { action = Action::FORWARD;  statusText = "Forward"; }
  else                                { action = Action::BACKWARD; statusText = "Backward"; }

  motor->drive(action, mag);

  // Route through the single status channel; the OLED extra buffer (with the
  // STEER value) is rebuilt by ModeManager::setStatusText() for this mode.
  if (modeMgr) modeMgr->setStatusText(statusText);
}
