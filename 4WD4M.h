#pragma once

#include <Arduino.h>
#include "MotorControl.h"

// Forward declare ModeManager to avoid header cycles
class ModeManager;

/**
 * Four wheel drive, 4 motor (4WD4M) Bluetooth-mode handler.
 *
 * This module encapsulates the legacy single-character commands (F/B/L/R/S)
 * and SPDnnn handling that were previously implemented inside ModeManager.
 *
 * Usage:
 *   FourWD4M::handleCommand(cmdBuf, motor, speed, modeManager);
 *
 * The handler does not own the motor/modeManager pointers. Status text is
 * routed through ModeManager::setStatusText() so the OLED never flickers
 * between the drive status and the manager's own status text.
 */
class FourWD4M {
public:
  FourWD4M() = default;
  ~FourWD4M() = default;

  /**
   * Handle a command string in the context of Bluetooth/manual control.
   *
   * - If the command is a single legacy char (F/B/L/R/S) it will drive the motor.
   * - If the command starts with "SPD" it will update the speed reference
   *   (SPD0 = remote safe-stop is ignored to preserve the speed setting).
   *
   * Parameters:
   *   cmdBuf    - null-terminated command string (trimmed)
   *   motor     - pointer to MotorControl (may be nullptr)
   *   speed     - reference to current speed value (will be updated for SPD)
   *   modeMgr   - pointer to ModeManager (may be nullptr) used for status updates
   *
   * Returns true if the command was recognized and handled by this module.
   */
  bool handleCommand(const char* cmdBuf, MotorControl* motor, uint16_t &speed, ModeManager* modeMgr);
};
