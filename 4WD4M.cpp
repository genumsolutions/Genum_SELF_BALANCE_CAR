#include "4WD4M.h"
#include "ModeManager.h"
#include "Config.h"
#include <string.h>

bool FourWD4M::handleCommand(const char* cmdBuf, MotorControl* motor, uint16_t &speed, ModeManager* modeMgr) {
  if (!cmdBuf || cmdBuf[0] == '\0') return false;

  // Single-char legacy commands (F/B/L/R/S)
  if (strlen(cmdBuf) == 1) {
    char c = cmdBuf[0];
    if (c == 'F' || c == 'B' || c == 'L' || c == 'R' || c == 'S') {
      const char* statusText = "Stopped";
      if (c == 'F') {
        if (motor) motor->drive(Action::FORWARD, speed);
        statusText = "Forward";
      } else if (c == 'B') {
        if (motor) motor->drive(Action::BACKWARD, speed);
        statusText = "Backward";
      } else if (c == 'L') {
        if (motor) motor->drive(Action::LEFT, speed);
        statusText = "Left";
      } else if (c == 'R') {
        if (motor) motor->drive(Action::RIGHT, speed);
        statusText = "Right";
      } else {
        if (motor) motor->drive(Action::STOP, 0);
        statusText = "Stopped";
      }
      // Route through the single status channel so ModeManager::run() never
      // overwrites this text with stale status (prevents OLED flicker).
      if (modeMgr) modeMgr->setStatusText(statusText);
      return true;
    }
    return false;
  }

  // SPDnnn handling
  if (strncasecmp(cmdBuf, "SPD", 3) == 0) {
    int val = atoi(cmdBuf + 3);
    if (val <= 0) {
      // SPD0 = safe-stop sent by the remote on disconnect. Keep the last speed
      // setting so the car does not jump back to MIN_SPEED on reconnect.
      // (In 2WD1M, SPD0 means stop and is handled by the 2WD1M drive handler.)
      return true;
    }
    if (val < static_cast<int>(MIN_SPEED)) val = MIN_SPEED;
    if (val > static_cast<int>(MAX_SPEED)) val = MAX_SPEED;
    speed = static_cast<uint16_t>(val);

    if (modeMgr) modeMgr->setStatusText("Speed set");
    return true;
  }

  // Not handled here
  return false;
}
