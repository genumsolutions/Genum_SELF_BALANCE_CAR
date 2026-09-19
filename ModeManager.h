#pragma once

#include "Config.h"
#include <Arduino.h>
#include "MotorControl.h"
#include "OledDisplay.h"
#include "CommInterface.h"
#include "ParamsStore.h"

class AutoControl;

class ModeManager {
public:
  enum Mode {
    BT = 0,
    SERVER,
    CLIENT,
    PATH,
    OBS_US,
    OBS_IR,
    MANUAL,
    AUTO,
    M2WD1M,
    MODE_COUNT
  };

  typedef uint32_t (*NowFn)();

  ModeManager(MotorControl* motor, CommInterface* primaryComm, OledDisplay* oled);
  ~ModeManager();

  void run();
  void handleCommand(const char* cmd);
  void handleIncomingPayload(const char* payload);
  void setMode(Mode m);
  void cycleMode();
  void setComm(CommInterface* c);
  void setAuxComm(CommInterface* c);
  void setExtraInfo(const char* info);
  void setSpeed(int newSpeed);
  void resetFailsafe();
  void setNowProvider(NowFn nowFn);

  // Single status channel: drive handlers route their status text through here
  // so ModeManager::run() never overrides the OLED with stale text (flicker fix).
  void setStatusText(const char* status);

  // Applies the persisted boot state (mode + speed) with all mode-entry side
  // effects (motor stop, failsafe reset, OLED refresh). Called from setup().
  void applyBootState();

  int getSpeed() const;
  Mode getMode() const;
  const char* getModeString() const;
  bool isConnectedNowPublic() const;

  // Small public accessors required by sketch
  AutoControl* getAutoControl() { return autoControl_; }
  size_t getStatusText(char* buf, size_t bufLen) const;

  // Mapping helper (moved here from ModeMapping)
  static Mode mapModeTypeToMode(ModeType mt);

  // ---- Mode registry (fleet-standard, mirrors wireless car D-2) ----
  // One entry per mode: canonical token, display name, capability flags.
  // Live modes (avail==LIVE) are the ONLY ones that accept drive commands.
  // 2026-09-15 (owner matrix): 4WD4M + AUTO live; everything else CS.
  enum class ModeAvail : uint8_t {
    LIVE = 0,
    WIP,
    CS
  };
  struct ModeEntry {
    Mode mode;
    const char* token;       // canonical protocol token (remote MODE_CMDS[] parity)
    const char*displayName;  // human-readable (OLED only, never protocol)
    bool usesSignedSpd;      // accepts signed SPD±255 (2WD1M-style handler)
    bool runsAutonomous;     // command silence is normal (failsafe exemption)
    bool acceptsDrive;       // accepts F/B/L/R/S direction letters
    ModeAvail avail;         // LIVE / WIP / CS — announced via CAPS + ;CAP=STUB
    bool acceptsBtDrive;     // Bluetooth transport may DRIVE this mode
    bool isStub() const { return avail != ModeAvail::LIVE; }  // WIP + CS inert
  };
  static const ModeEntry MODE_REGISTRY[MODE_COUNT];
  static const ModeEntry& registryFor(Mode m);
  bool isCurrentModeStub() const { return registryFor(currentMode_).isStub(); }

  /** Fleet availability map for clients: "4WD4M:LIVE;AUTO:LIVE;...;2WD1M:CS"
   *  (device order). Sent on STATE lines as CAPS;... after the STATE line. */
  void buildCapsMap(char* buf, size_t bufLen) const;

private:
  // helpers
  static const char* modeToString(Mode m);
  static const char* modeToCommandToken(Mode m);
  void buildAndSendExtraBuf();
  void composeOledFrame();  // R-20b: build extras into extraInfo_ + AUTO tilt (no drawing)
  void drawOledStatusPeriodic();  // R-20b: change-gated periodic redraw
  void checkFailsafe();
  void sendState();
  size_t readLineFromComm(CommInterface* c, char* buf, size_t bufLen, unsigned long timeoutMs);
  void setModeFromString(const char* modeStr);
  static void trimWhitespace(char* s);

  // Debounced persistence of the boot state (mode + speed).
  void scheduleModeSpeedPersist();
  void flushModeSpeedPersistIfDue();

  // internal helper used by implementation
  bool isConnectedNow() const;

  // telemetry struct
  struct Telemetry {
    bool hasKp; float kp;
    bool hasKi; float ki;
    bool hasKd; float kd;
    bool hasOut; int out;
    bool hasOff; float off;
    void clearRuntimeOnly() { hasOut = false; }
  };

  // members
  MotorControl* motor_;
  CommInterface* comm_;
  CommInterface* auxComm_;
  OledDisplay* oled_;
  Mode currentMode_;
  uint32_t lastCommandTimeMs_;
  uint16_t speed_;
  bool failsafeActive_;
  uint32_t failsafeStartMs_;
  bool readyDisplayed_;
  bool lastConnected_;
  uint32_t lastOledMs_;
  NowFn nowFn_;
  AutoControl* autoControl_;

  // throttle Bluetooth telemetry
  uint32_t lastBtMs_;
  // throttle authoritative STATE broadcast
  uint32_t lastStateMs_;

  char statusText_[STATUS_TEXT_LEN];
  char extraInfo_[EXTRA_INFO_LEN];
  char lastOledStatus_[STATUS_TEXT_LEN];
  char lastOledExtra_[EXTRA_INFO_LEN];  // R-20b: last frame drawn (extras compare)
  Telemetry currentTelemetry_;
};
