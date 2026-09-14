// ModeManager.cpp
#include "ModeManager.h"
#include "AutoControl.h"
#include "ParamsStore.h"
#include "Config.h"
#include "4WD4M.h"
#include "2WD1M.h"
#include <Arduino.h>
#include <string.h>
#include <ctype.h>
#include "esp_task_wdt.h"

// -----------------------------
// Helpers
// -----------------------------
static uint32_t defaultNow() { return millis(); }

static const char* strcasestr_simple(const char* haystack, const char* needle) {
  if (!haystack || !needle) return nullptr;
  size_t nlen = strlen(needle);
  if (nlen == 0) return haystack;
  for (const char* p = haystack; *p; ++p) {
    size_t i = 0;
    while (p[i] && needle[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) ++i;
    if (i == nlen) return p;
  }
  return nullptr;
}

static bool parseFloatToken(const char* src, const char* key, float* out) {
  const char* p = strcasestr_simple(src, key);
  if (!p) return false;
  p += strlen(key);
  if (*p == ':' || *p == '=') ++p;
  while (*p && isspace((unsigned char)*p)) ++p;
  *out = atof(p);
  return true;
}
static bool parseIntToken(const char* src, const char* key, int* out) {
  const char* p = strcasestr_simple(src, key);
  if (!p) return false;
  p += strlen(key);
  if (*p == ':' || *p == '=') ++p;
  while (*p && isspace((unsigned char)*p)) ++p;
  *out = atoi(p);
  return true;
}

// Remote debounce state (kept as in original)
static const unsigned long REMOTE_DEBOUNCE_MS = 350; // ms
static unsigned long lastRemoteOutMs = 0;
static int lastRemoteOutVal = -1;
static unsigned long lastRemoteSpdMs = 0;
static int lastRemoteSpdVal = -1;

// 2WD1M drive handler (kept module-local; reset on mode entry)
static TwoWD1M g_2wd1mHandler;

// -----------------------------
// Debounced persistence (module-local, avoids header changes)
// -----------------------------
static PersistedParams g_pendingParams;
static bool g_pendingSaveFlag = false;
static unsigned long g_pendingSaveRequestedMs = 0;
static constexpr unsigned long PARAMS_SAVE_DEBOUNCE_MS = 1000; // 1s debounce

static void schedulePersistParamsDebounced(const PersistedParams& p) {
  g_pendingParams = p;
  g_pendingSaveFlag = true;
  g_pendingSaveRequestedMs = millis();
}

static void flushPendingPersistIfDue() {
  if (!g_pendingSaveFlag) return;
  unsigned long now = millis();
  if (now - g_pendingSaveRequestedMs >= PARAMS_SAVE_DEBOUNCE_MS) {
    paramsSaveAsync(g_pendingParams);
    g_pendingSaveFlag = false;
    // update request time so repeated scheduling won't immediately re-trigger
    g_pendingSaveRequestedMs = now;
  }
}

// -----------------------------
// Debounced boot-state (mode + speed) persistence
// -----------------------------
static bool g_pendingModeSpeedSave = false;
static unsigned long g_modeSpeedSaveMs = 0;
static constexpr unsigned long MODE_SPEED_SAVE_DEBOUNCE_MS = 1000; // 1s debounce

void ModeManager::scheduleModeSpeedPersist() {
  g_pendingModeSpeedSave = true;
  g_modeSpeedSaveMs = millis();
}

void ModeManager::flushModeSpeedPersistIfDue() {
  if (!g_pendingModeSpeedSave) return;
  unsigned long now = millis();
  if (now - g_modeSpeedSaveMs >= MODE_SPEED_SAVE_DEBOUNCE_MS) {
    saveBootState(static_cast<uint8_t>(currentMode_), speed_);
    g_pendingModeSpeedSave = false;
    g_modeSpeedSaveMs = now;
  }
}

// -----------------------------
// ModeMapping function (kept here previously)
// -----------------------------
ModeManager::Mode ModeManager::mapModeTypeToMode(ModeType mt) {
  switch (mt) {
    case MODE_BT:        return ModeManager::Mode::BT;
    case MODE_ESPSERVER: return ModeManager::Mode::SERVER;
    case MODE_ESPCLIENT: return ModeManager::Mode::CLIENT;
    case MODE_PATH:      return ModeManager::Mode::PATH;
    case MODE_OBS_US:    return ModeManager::Mode::OBS_US;
    case MODE_OBS_IR:    return ModeManager::Mode::OBS_IR;
    case MODE_MANUAL:    return ModeManager::Mode::MANUAL;
    case MODE_AUTO:      return ModeManager::Mode::AUTO;
    case MODE_2WD1M:     return ModeManager::Mode::M2WD1M;
    default:             return ModeManager::Mode::BT;
  }
}

// Canonical command tokens expected by the remote (MODE_CMDS[] on the remote).
const char* ModeManager::modeToCommandToken(Mode m) {
  switch (m) {
    case Mode::BT:      return "BT";
    case Mode::SERVER:  return "ESP_SER";
    case Mode::CLIENT:  return "ESP_CLI";
    case Mode::PATH:    return "PATH";
    case Mode::OBS_US:  return "OBS_US";
    case Mode::OBS_IR:  return "OBS_IR";
    case Mode::MANUAL:  return "MAN";
    case Mode::AUTO:    return "AUTO";
    case Mode::M2WD1M:  return "2WD1M";
    default:            return "BT";
  }
}

// -----------------------------
// ModeManager Implementation
// -----------------------------
ModeManager::ModeManager(MotorControl* motor, CommInterface* primaryComm, OledDisplay* oled)
  : motor_(motor),
    comm_(primaryComm),
    auxComm_(nullptr),
    oled_(oled),
    currentMode_(Mode::BT),
    lastCommandTimeMs_(0),
    speed_(MIN_SPEED),
    failsafeActive_(false),
    failsafeStartMs_(0),
    readyDisplayed_(false),
    lastConnected_(false),
    lastOledMs_(0),
    nowFn_(defaultNow),
    autoControl_(nullptr),
    lastBtMs_(0),
    lastStateMs_(0)
{
  statusText_[0] = '\0';
  extraInfo_[0] = '\0';
  lastOledStatus_[0] = '\0';

  currentTelemetry_.hasKp = false;
  currentTelemetry_.kp = 0.0f;
  currentTelemetry_.hasKi = false;
  currentTelemetry_.ki = 0.0f;
  currentTelemetry_.hasKd = false;
  currentTelemetry_.kd = 0.0f;
  currentTelemetry_.hasOut = false;
  currentTelemetry_.out = 0;
  currentTelemetry_.hasOff = false;
  currentTelemetry_.off = 0.0f;

  if (motor_) {
    autoControl_ = new AutoControl(motor_, oled_, this);
  }

  // NOTE: Persisted state (PID params, last mode + speed) is NOT restored here.
  // This constructor runs at global-init time, BEFORE nvs_flash_init() (which
  // is called by initArduino() right before setup()), so Preferences.begin()
  // would fail with NOT_INITIALIZED and the car would always boot into
  // BLUETOOTH / MIN_SPEED. Restore happens in applyBootState() from setup().
}

ModeManager::~ModeManager() {
  if (autoControl_) {
    delete autoControl_;
    autoControl_ = nullptr;
  }
}

const char* ModeManager::modeToString(Mode m) {
  switch (m) {
    case Mode::BT: return "BLUETOOTH";
    case Mode::SERVER: return "SERVER";
    case Mode::CLIENT: return "CLIENT";
    case Mode::PATH: return "PATH";
    case Mode::OBS_US: return "OBSTACLE(US)";
    case Mode::OBS_IR: return "OBSTACLE(IR)";
    case Mode::MANUAL: return "MANUAL";
    case Mode::AUTO: return "AUTONOMOUS";
    case Mode::M2WD1M: return "2WD1M";
    default: return "UNKNOWN";
  }
}

void ModeManager::setComm(CommInterface* newComm) { if (newComm) comm_ = newComm; }
void ModeManager::setAuxComm(CommInterface* aux) { auxComm_ = aux; }

void ModeManager::setExtraInfo(const char* info) {
  if (!info) { extraInfo_[0] = '\0'; return; }
  strncpy(extraInfo_, info, EXTRA_INFO_LEN - 1);
  extraInfo_[EXTRA_INFO_LEN - 1] = '\0';
}

size_t ModeManager::getStatusText(char* buf, size_t bufLen) const {
  if (!buf || bufLen == 0) return 0;
  strncpy(buf, statusText_, bufLen - 1);
  buf[bufLen - 1] = '\0';
  return strlen(buf);
}

int ModeManager::getSpeed() const { return static_cast<int>(speed_); }
ModeManager::Mode ModeManager::getMode() const { return currentMode_; }
const char* ModeManager::getModeString() const { return modeToString(currentMode_); }

bool ModeManager::isConnectedNowPublic() const {
  return isConnectedNow();
}

bool ModeManager::isConnectedNow() const {
  return comm_ ? comm_->connected() : false;
}

void ModeManager::setMode(Mode newMode) {
  currentMode_ = newMode;
  if (motor_) motor_->drive(Action::STOP, 0);

  failsafeActive_ = false;
  readyDisplayed_ = false;
  lastCommandTimeMs_ = nowFn_();

  if (autoControl_ && newMode != Mode::AUTO) {
    autoControl_->resetFall();
  }

  // Entering 2WD1M with stale joystick state could move the car instantly:
  // reset the handler so nothing is applied until the remote sends new values.
  if (newMode == Mode::M2WD1M) {
    g_2wd1mHandler.reset();
  }

  if (autoControl_ && newMode == Mode::AUTO) {
    if (motor_) motor_->drive(Action::STOP, 0);
    delay(10);

    PersistedParams persisted;
    if (paramsLoad(persisted)) {
      autoControl_->setPID(persisted.kp, persisted.ki, persisted.kd);
      autoControl_->setImuOffset(persisted.off);
      Serial.printf("[MODE] Applied persisted params on AUTO entry Kp=%.3f Ki=%.3f Kd=%.3f OFF=%.2f\n",
                    persisted.kp, persisted.ki, persisted.kd, persisted.off);
    }
    autoControl_->resetFall();
  }

  snprintf(statusText_, STATUS_TEXT_LEN, "Mode: %s", modeToString(currentMode_));

  // Notify the remote of the authoritative mode immediately (if connected).
  sendState();

  // Persist the boot state (debounced; the write itself is cheap and rare).
  scheduleModeSpeedPersist();

  if (oled_) {
    buildAndSendExtraBuf();
    lastOledMs_ = nowFn_();
    strncpy(lastOledStatus_, statusText_, STATUS_TEXT_LEN - 1);
    lastOledStatus_[STATUS_TEXT_LEN - 1] = '\0';
  }
}

void ModeManager::setStatusText(const char* status) {
  if (!status) return;
  snprintf(statusText_, STATUS_TEXT_LEN, "%s", status);
  if (!oled_) return;
  // AUTO overwrites the status with the live tilt angle; 2WD1M needs the
  // freshly composed extra buffer (SPD + STEER). Both are handled by
  // buildAndSendExtraBuf(); every other mode draws statusText_ directly.
  if (currentMode_ == Mode::AUTO || currentMode_ == Mode::M2WD1M) {
    buildAndSendExtraBuf();
  } else {
    oled_->draw(statusText_, getSpeed(), isConnectedNow(), modeToString(currentMode_), extraInfo_);
  }
}

// Applies the persisted boot mode/speed with the same side effects as
// setMode() but without changing the current mode (already restored here).
// Must run from setup(): NVS (Preferences) is only usable after nvs_flash_init(),
// which the Arduino core performs right before setup() — NOT at global-ctor time.
void ModeManager::applyBootState() {
  // --- Restore last mode + speed ---
  uint8_t bootMode = 0xFF;
  uint16_t bootSpeed = 0xFFFF;
  if (loadBootState(bootMode, bootSpeed)) {
    if (bootMode < MODE_COUNT) {
      currentMode_ = static_cast<Mode>(bootMode);
      Serial.printf("[MODE] Restored mode=%s\n", modeToString(currentMode_));
    }
    if (bootSpeed >= static_cast<uint16_t>(MIN_SPEED) && bootSpeed <= static_cast<uint16_t>(MAX_SPEED)) {
      speed_ = bootSpeed;
      Serial.printf("[MODE] Restored speed=%u\n", (unsigned)speed_);
    }
  } else {
    Serial.println("[MODE] No boot state found; defaulting to BT / MIN_SPEED.");
  }

  // --- Restore persisted PID params (same as constructor would, but NVS is ready now) ---
  PersistedParams persisted;
  if (paramsLoad(persisted)) {
    if (autoControl_) {
      autoControl_->applyReceivedTelemetry(persisted);
      autoControl_->setPID(persisted.kp, persisted.ki, persisted.kd);
      autoControl_->setImuOffset(persisted.off);
    }
    currentTelemetry_.hasKp = true; currentTelemetry_.kp = persisted.kp;
    currentTelemetry_.hasKi = true; currentTelemetry_.ki = persisted.ki;
    currentTelemetry_.hasKd = true; currentTelemetry_.kd = persisted.kd;
    currentTelemetry_.hasOff = true; currentTelemetry_.off = persisted.off;
    if (persisted.lastOut >= 0) { currentTelemetry_.hasOut = true; currentTelemetry_.out = persisted.lastOut; }
    Serial.printf("[MODE] Loaded persisted params Kp=%.3f Ki=%.3f Kd=%.3f OFF=%.2f OUT=%d\n",
                  persisted.kp, persisted.ki, persisted.kd, persisted.off, persisted.lastOut);
  } else {
    Serial.println("[MODE] No persisted params found; using defaults.");
  }

  if (motor_) motor_->drive(Action::STOP, 0);

  failsafeActive_ = false;
  readyDisplayed_ = false;
  lastCommandTimeMs_ = nowFn_();

  if (autoControl_ && currentMode_ != Mode::AUTO) {
    autoControl_->resetFall();
  }

  if (autoControl_ && currentMode_ == Mode::AUTO) {
    if (motor_) motor_->drive(Action::STOP, 0);
    autoControl_->resetFall();
  }

  snprintf(statusText_, STATUS_TEXT_LEN, "Mode: %s", modeToString(currentMode_));

  if (oled_) {
    buildAndSendExtraBuf();
    lastOledMs_ = nowFn_();
    strncpy(lastOledStatus_, statusText_, STATUS_TEXT_LEN - 1);
    lastOledStatus_[STATUS_TEXT_LEN - 1] = '\0';
  }
}

void ModeManager::cycleMode() {
  int next = static_cast<int>(currentMode_) + 1;
  if (next >= MODE_COUNT || next < 0) next = 0;
  setMode(static_cast<Mode>(next));
}

void ModeManager::trimWhitespace(char* s) {
  if (!s) return;
  char* start = s;
  while (*start && isspace((unsigned char)*start)) start++;
  if (start != s) memmove(s, start, strlen(start) + 1);
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

void ModeManager::buildAndSendExtraBuf() {
  if (!oled_) return;

  float showKp = 0.0f, showKi = 0.0f, showKd = 0.0f, showOff = 0.0f;
  int showOut = -1;

  if (currentTelemetry_.hasKp) showKp = currentTelemetry_.kp;
  if (currentTelemetry_.hasKi) showKi = currentTelemetry_.ki;
  if (currentTelemetry_.hasKd) showKd = currentTelemetry_.kd;
  if (currentTelemetry_.hasOff) showOff = currentTelemetry_.off;
  if (currentTelemetry_.hasOut) showOut = currentTelemetry_.out;

  if (autoControl_) {
    float kp = 0.0f, ki = 0.0f, kd = 0.0f;
    autoControl_->getPIDGains(kp, ki, kd);
    if (!currentTelemetry_.hasKp) showKp = kp;
    if (!currentTelemetry_.hasKi) showKi = ki;
    if (!currentTelemetry_.hasKd) showKd = kd;

    if (!currentTelemetry_.hasOff) showOff = autoControl_->getImuOffset();

    int acOut = autoControl_->getLastOut();
    if (acOut >= 0 && !currentTelemetry_.hasOut) showOut = acOut;
  }

  int obsVal = autoControl_ ? (autoControl_->hasObstacle() ? 1 : 0) : 0;
  int fsVal = failsafeActive_ ? 1 : 0;
  int spdVal = static_cast<int>(speed_);

  char extraBufLocal[EXTRA_INFO_LEN];
  if (showOut >= 0) {
    snprintf(extraBufLocal, sizeof(extraBufLocal),
             "Kp=%.3f,Ki=%.3f,Kd=%.3f,OUT=%03d%%,OFF=%+.2fdeg,OBS=%d,FS=%d,SPD=%d",
             showKp, showKi, showKd, showOut, showOff, obsVal, fsVal, spdVal);
  } else {
    snprintf(extraBufLocal, sizeof(extraBufLocal),
             "Kp=%.3f,Ki=%.3f,Kd=%.3f,OFF=%+.2fdeg,OBS=%d,FS=%d,SPD=%d",
             showKp, showKi, showKd, showOff, obsVal, fsVal, spdVal);
  }

  // 2WD1M: only speed + steer matter for the OLED (PID fields are irrelevant).
  if (currentMode_ == Mode::M2WD1M) {
    snprintf(extraBufLocal, sizeof(extraBufLocal), "SPD=%d,STEER=%d",
             spdVal, g_2wd1mHandler.getServo());
  }

  if (currentMode_ == Mode::AUTO && autoControl_) {
    float ang = autoControl_->getTiltAngle();
    snprintf(statusText_, STATUS_TEXT_LEN, "%+.2f", ang);
  }

  char status[STATUS_TEXT_LEN];
  getStatusText(status, sizeof(status));

  oled_->draw(status, getSpeed(), isConnectedNow(), getModeString(), extraBufLocal);
}

// Authoritative state announcement understood by the remote
// (STATE;MODE=<token>;SPD=<speed>;STATUS=<status>).
void ModeManager::sendState() {
  if (!comm_ || !comm_->connected()) return;

  char buf[128];
  snprintf(buf, sizeof(buf), "STATE;MODE=%s;SPD=%d;STATUS=%s\n",
           modeToCommandToken(currentMode_), static_cast<int>(speed_),
           statusText_[0] ? statusText_ : "-");
  comm_->write(buf, strlen(buf));
}

void ModeManager::handleIncomingPayload(const char* payload) {
  if (!payload) return;

#ifdef ENABLE_DEBUG_HEAP_PRINTS
  Serial.printf("RX RAW: '%s'\n", payload);
#endif

  bool hasAnyPidToken = false;
  float fval = 0.0f;
  int ival = 0;

  if (parseFloatToken(payload, "Kp", &fval)) {
    currentTelemetry_.hasKp = true;
    currentTelemetry_.kp = fval;
    hasAnyPidToken = true;
  }
  if (parseFloatToken(payload, "Ki", &fval)) {
    currentTelemetry_.hasKi = true;
    currentTelemetry_.ki = fval;
    hasAnyPidToken = true;
  }
  if (parseFloatToken(payload, "Kd", &fval)) {
    currentTelemetry_.hasKd = true;
    currentTelemetry_.kd = fval;
    hasAnyPidToken = true;
  }

  if (parseIntToken(payload, "OUT", &ival)) {
    if (ival < 0) ival = 0;
    if (ival > 100) ival = 100;
    unsigned long now = millis();
    currentTelemetry_.hasOut = true;
    currentTelemetry_.out = ival;
    lastRemoteOutVal = ival;
    lastRemoteOutMs = now;
  }

  bool hasOffToken = false;
  if (parseFloatToken(payload, "OFF", &fval)) {
    if (fval < -90.0f) fval = -90.0f;
    if (fval > 90.0f) fval = 90.0f;
    currentTelemetry_.hasOff = true;
    currentTelemetry_.off = fval;
    hasOffToken = true;
  }

  if (parseIntToken(payload, "SPD", &ival)) {
    if (ival <= 0) {
      // SPD0 = safe-stop sent by the remote on disconnect. Do NOT change the
      // speed setting: clamping it to MIN_SPEED makes the next STATE echo
      // "SPD=100" and the remote's display jumps back to minimum on reconnect.
      // In 2WD1M, SPD0 means stop and is consumed by the drive handler above.
      Serial.println("[MODE] SPD0 ignored (safe-stop, speed setting preserved)");
    } else {
      if (ival < static_cast<int>(MIN_SPEED)) ival = MIN_SPEED;
      if (ival > static_cast<int>(MAX_SPEED)) ival = MAX_SPEED;
      unsigned long now = millis();
      speed_ = static_cast<uint16_t>(ival);
      lastRemoteSpdVal = ival;
      lastRemoteSpdMs = now;
      scheduleModeSpeedPersist();
      if (oled_) {
        currentTelemetry_.clearRuntimeOnly();
        buildAndSendExtraBuf();
      }
    }
  }

#ifdef ENABLE_DEBUG_HEAP_PRINTS
  Serial.print("PARSED: ");
  if (currentTelemetry_.hasKp) { Serial.print("Kp="); Serial.print(currentTelemetry_.kp); } else Serial.print("Kp=N/A");
  Serial.print(" ");
  if (currentTelemetry_.hasKi) { Serial.print("Ki="); Serial.print(currentTelemetry_.ki); } else Serial.print("Ki=N/A");
  Serial.print(" ");
  if (currentTelemetry_.hasKd) { Serial.print("Kd="); Serial.print(currentTelemetry_.kd); } else Serial.print("Kd=N/A");
  Serial.print(" OUT=");
  Serial.print(currentTelemetry_.hasOut ? currentTelemetry_.out : -1);
  Serial.print(" OFF=");
  if (currentTelemetry_.hasOff) Serial.print(currentTelemetry_.off); else Serial.print("N/A");
  Serial.print(" SPD=");
  Serial.println(speed_);
#endif

  if (hasAnyPidToken && autoControl_) {
    float curKp = 0.0f, curKi = 0.0f, curKd = 0.0f;
    autoControl_->getPIDGains(curKp, curKi, curKd);

    float applyKp = currentTelemetry_.hasKp ? currentTelemetry_.kp : curKp;
    float applyKi = currentTelemetry_.hasKi ? currentTelemetry_.ki : curKi;
    float applyKd = currentTelemetry_.hasKd ? currentTelemetry_.kd : curKd;

    autoControl_->setPID(applyKp, applyKi, applyKd);

    currentTelemetry_.clearRuntimeOnly();
    currentTelemetry_.hasKp = true; currentTelemetry_.kp = applyKp;
    currentTelemetry_.hasKi = true; currentTelemetry_.ki = applyKi;
    currentTelemetry_.hasKd = true; currentTelemetry_.kd = applyKd;

    if (oled_) buildAndSendExtraBuf();

    PersistedParams p;
    p.kp = applyKp; p.ki = applyKi; p.kd = applyKd;
    p.off = currentTelemetry_.hasOff ? currentTelemetry_.off : (autoControl_ ? autoControl_->getImuOffset() : 0.0f);
    p.lastOut = currentTelemetry_.hasOut ? currentTelemetry_.out : autoControl_->getLastOut();

    // Debounced persist
    schedulePersistParamsDebounced(p);
  }

  if (hasOffToken && autoControl_) {
    autoControl_->setImuOffset(currentTelemetry_.off);

    PersistedParams p;
    float kp = 0.0f, ki = 0.0f, kd = 0.0f;
    autoControl_->getPIDGains(kp, ki, kd);
    p.kp = kp; p.ki = ki; p.kd = kd;
    p.off = currentTelemetry_.off;
    p.lastOut = currentTelemetry_.hasOut ? currentTelemetry_.out : autoControl_->getLastOut();

    // Calibration OFF is important; persist synchronously to ensure immediate effect
    paramsSaveSync(p);

    currentTelemetry_.hasOff = false;
    if (oled_) buildAndSendExtraBuf();
  }

  if (currentTelemetry_.hasOut) {
    PersistedParams p;
    float kp = 0.0f, ki = 0.0f, kd = 0.0f;
    if (autoControl_) autoControl_->getPIDGains(kp, ki, kd);
    p.kp = currentTelemetry_.hasKp ? currentTelemetry_.kp : kp;
    p.ki = currentTelemetry_.hasKi ? currentTelemetry_.ki : ki;
    p.kd = currentTelemetry_.hasKd ? currentTelemetry_.kd : kd;
    p.off = currentTelemetry_.hasOff ? currentTelemetry_.off : (autoControl_ ? autoControl_->getImuOffset() : 0.0f);
    p.lastOut = currentTelemetry_.out;

    // Debounced persist
    schedulePersistParamsDebounced(p);
  }

  if (oled_) buildAndSendExtraBuf();
}

void ModeManager::handleCommand(const char* cmdC) {
  if (!cmdC) return;
  char cmdBuf[128];
  strncpy(cmdBuf, cmdC, sizeof(cmdBuf) - 1);
  cmdBuf[sizeof(cmdBuf) - 1] = '\0';
  trimWhitespace(cmdBuf);
  if (cmdBuf[0] == '\0') return;

  lastCommandTimeMs_ = nowFn_();
  failsafeActive_ = false;
  readyDisplayed_ = false;

  if (strncasecmp(cmdBuf, "CFG;", 4) == 0) {
    memmove(cmdBuf, cmdBuf + 4, strlen(cmdBuf + 4) + 1);
  }

  // REQ_STATE: the remote asks for the authoritative state on connect / stale telemetry.
  if (strncasecmp(cmdBuf, "REQ_STATE", 9) == 0) {
    sendState();
    return;
  }

  // ---- 2WD1M mode: signed SPD / SERVO drive commands (before token parsing,
  //      because "SPD<n>" must reach the drive handler, not the speed setter) ----
  if (currentMode_ == Mode::M2WD1M) {
    bool handled = g_2wd1mHandler.handleCommand(cmdBuf, motor_, speed_, this);
    if (handled) return;
  }
  // -------------------------------------------------------------------------------

  // If payload contains token-style fields, delegate to handleIncomingPayload
  if (strcasestr_simple(cmdBuf, "Kp") || strcasestr_simple(cmdBuf, "Ki") ||
      strcasestr_simple(cmdBuf, "Kd") || strcasestr_simple(cmdBuf, "OFF") ||
      strcasestr_simple(cmdBuf, "OUT") || strcasestr_simple(cmdBuf, "SPD")) {
    handleIncomingPayload(cmdBuf);
    return;
  }

  // PID: legacy full command
  if (strncmp(cmdBuf, "PID:", 4) == 0) {
    float kp = 0.0f, ki = 0.0f, kd = 0.0f;
    if (sscanf(cmdBuf + 4, "KP=%f,KI=%f,KD=%f", &kp, &ki, &kd) == 3 ||
        sscanf(cmdBuf + 4, "%f,%f,%f", &kp, &ki, &kd) == 3) {
      if (autoControl_) autoControl_->setPID(kp, ki, kd);

      PersistedParams p;
      p.kp = kp; p.ki = ki; p.kd = kd;
      p.off = autoControl_ ? autoControl_->getImuOffset() : 0.0f;
      p.lastOut = autoControl_ ? autoControl_->getLastOut() : -1;

      // Debounced persist
      schedulePersistParamsDebounced(p);

      currentTelemetry_.clearRuntimeOnly();
      currentTelemetry_.hasKp = true; currentTelemetry_.kp = kp;
      currentTelemetry_.hasKi = true; currentTelemetry_.ki = ki;
      currentTelemetry_.hasKd = true; currentTelemetry_.kd = kd;
      if (oled_) buildAndSendExtraBuf();
      snprintf(statusText_, STATUS_TEXT_LEN, "PID Updated");
      lastOledMs_ = nowFn_();
    } else {
      snprintf(statusText_, STATUS_TEXT_LEN, "PID Parse Err");
      if (oled_) oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extraInfo_);
    }
    return;
  }

  // Calibration
  if (strncmp(cmdBuf, "CAL:OFFSET", 10) == 0) {
    if (autoControl_) {
      snprintf(statusText_, STATUS_TEXT_LEN, "Calibrating...");
      if (oled_) oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extraInfo_);
      autoControl_->calibrateImuOffset();
      float off = autoControl_->getImuOffset();
      snprintf(statusText_, STATUS_TEXT_LEN, "Offset: %.2f", off);
      currentTelemetry_.hasOff = false;
      char extra[EXTRA_INFO_LEN];
      float kp, ki, kd;
      autoControl_->getPIDGains(kp, ki, kd);
      snprintf(extra, sizeof(extra), "Kp=%.2f Ki=%.2f Kd=%.2f OFF=%+.2f", kp, ki, kd, off);
      setExtraInfo(extra);

      PersistedParams p;
      p.kp = kp; p.ki = ki; p.kd = kd; p.off = off; p.lastOut = autoControl_->getLastOut();
      // Calibration OFF is important; persist synchronously
      paramsSaveSync(p);

      if (oled_) oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extra);
    }
    return;
  }

  // GET:PID
  if (strncmp(cmdBuf, "GET:PID", 7) == 0) {
    if (comm_ && comm_->connected() && autoControl_) {
      if (!autoControl_->isParamsInitialized()) {
        const char* reply = "NO_PARAMS\n";
        comm_->write(reply, strlen(reply));
      } else {
        float kp, ki, kd;
        autoControl_->getPIDGains(kp, ki, kd);
        float off = autoControl_->getImuOffset();
        int lastOut = autoControl_->getLastOut();
        char reply[128];
        if (lastOut >= 0) {
          snprintf(reply, sizeof(reply), "PID:%.2f,%.2f,%.2f;OFF:%+.2f;OUT:%03d\n", kp, ki, kd, off, lastOut);
        } else {
          snprintf(reply, sizeof(reply), "PID:%.2f,%.2f,%.2f;OFF:%+.2f\n", kp, ki, kd, off);
        }
        comm_->write(reply, strlen(reply));
      }
    }
    return;
  }

  // MODE_*
  if (strncmp(cmdBuf, "MODE_", 5) == 0) {
    setModeFromString(cmdBuf + 5);
    return;
  }

  // ---- Delegate legacy single-char and SPD handling to 4WD4M when in BT mode ----
  static FourWD4M g_4wdHandler;
  if (currentMode_ == Mode::BT) {
    bool handled = g_4wdHandler.handleCommand(cmdBuf, motor_, speed_, this);
    if (handled) {
      // If handled, update OLED throttle timing similar to original behavior
      uint32_t now = nowFn_();
      if (now - lastOledMs_ >= OLED_MOVE_INTERVAL_MS) {
        lastOledMs_ = now;
      }
      return;
    }
  }
  // ---------------------------------------------------------------------------

  // Fallback: try to set mode from string
  setModeFromString(cmdBuf);
}

void ModeManager::checkFailsafe() {
  uint32_t now = nowFn_();
  bool connectedNow = isConnectedNow();

  if (connectedNow != lastConnected_) {
    snprintf(statusText_, STATUS_TEXT_LEN, connectedNow ? "Connected" : "Disconnected");
    if (oled_) {
      currentTelemetry_.clearRuntimeOnly();
      if (currentMode_ == Mode::AUTO) buildAndSendExtraBuf();
      else oled_->draw(statusText_, speed_, connectedNow, modeToString(currentMode_), extraInfo_);
    }
    lastConnected_ = connectedNow;
    failsafeActive_ = false;
    readyDisplayed_ = false;
    lastCommandTimeMs_ = now;
    return;
  }
  if (readyDisplayed_) return;

  if (!failsafeActive_ && (now - lastCommandTimeMs_ > FAILSAFE_TIMEOUT_MS)) {
    if (motor_) motor_->drive(Action::STOP, 0);
    failsafeActive_ = true;
    failsafeStartMs_ = now;
    if (oled_) buildAndSendExtraBuf();
    Serial.print("Free heap (Failsafe Stop): ");
    Serial.println(ESP.getFreeHeap());
    return;
  }
  if (failsafeActive_ && (now - failsafeStartMs_ > 1500)) {
    failsafeActive_ = false;
    if (currentMode_ == Mode::BT) {
      snprintf(statusText_, STATUS_TEXT_LEN, " !!! Ready !!! ");
      if (oled_) {
        currentTelemetry_.clearRuntimeOnly();
        if (currentMode_ == Mode::AUTO) buildAndSendExtraBuf();
        else oled_->draw(statusText_, 0, isConnectedNow(), modeToString(currentMode_), extraInfo_);
      }
    } else {
      if (oled_) oled_->draw("COMING SOON...", 0, isConnectedNow(), modeToString(currentMode_), extraInfo_);
    }
    readyDisplayed_ = true;
  }
}

size_t ModeManager::readLineFromComm(CommInterface* c, char* buf, size_t bufLen, unsigned long timeoutMs) {
  if (!c || !buf || bufLen == 0) return 0;
  size_t idx = 0;
  unsigned long start = millis();
  while (millis() - start < timeoutMs && idx < bufLen - 1) {
    if (c->available()) {
      int ch = c->read();
      if (ch < 0) continue;
      if (ch == '\r') continue;
      if (ch == '\n') break;
      buf[idx++] = static_cast<char>(ch);
    } else {
      yield();
    }
  }
  buf[idx] = '\0';
  ModeManager::trimWhitespace(buf);
  return idx;
}

void ModeManager::run() {
  esp_task_wdt_reset();

  // Flush any pending debounced persist if due
  flushPendingPersistIfDue();
  flushModeSpeedPersistIfDue();

  char cmdBuf[128];

  if (auxComm_ != nullptr && auxComm_->available()) {
    size_t n = readLineFromComm(auxComm_, cmdBuf, sizeof(cmdBuf), BT_READ_TIMEOUT_MS);
    if (n > 0) {
      handleCommand(cmdBuf);
    }
  }

  if (comm_ != nullptr && comm_->available()) {
    size_t n = readLineFromComm(comm_, cmdBuf, sizeof(cmdBuf), BT_READ_TIMEOUT_MS);
    if (n > 0) handleCommand(cmdBuf);
  }

  // Periodic STATE broadcast keeps the remote's mode/speed mirror fresh
  // (prevents the remote's stale-telemetry safe-stop while connected).
  if (comm_ != nullptr && comm_->connected()) {
    uint32_t now = nowFn_();
    if (now - lastStateMs_ >= STATE_INTERVAL_MS) {
      sendState();
      lastStateMs_ = now;
    }
  }

  checkFailsafe();

  if (currentMode_ == Mode::AUTO && autoControl_ != nullptr) {
    autoControl_->run();
    esp_task_wdt_reset();

    uint32_t now = nowFn_();
    const uint32_t BT_TELEM_MS = TELEMETRY_INTERVAL_MS;
    if (comm_ && comm_->connected() && (now - lastBtMs_ >= BT_TELEM_MS)) {
      float angle = autoControl_->getTiltAngle();
      float kp = 0.0f, ki = 0.0f, kd = 0.0f;
      autoControl_->getPIDGains(kp, ki, kd);
      float off = autoControl_->getImuOffset();

      int outVal = autoControl_->getLastOut();
      if (outVal < 0) outVal = 0;

      char btMsg[200];
      snprintf(btMsg, sizeof(btMsg),
               "TEL;Kp:%.2f;Ki:%.2f;Kd:%.2f;OUT:%03d;OFF:%+.2f;ANGLE:%+.2f\n",
               kp, ki, kd,
               outVal,
               off,
               angle);
      comm_->write(btMsg, strlen(btMsg));
      lastBtMs_ = now;
    }

    uint32_t nowO = nowFn_();
    if (nowO - lastOledMs_ >= OLED_MIN_INTERVAL_MS) {
      buildAndSendExtraBuf();
      lastOledMs_ = nowO;
    }
  } else {
    uint32_t now = nowFn_();
    if (now - lastOledMs_ >= OLED_MIN_INTERVAL_MS) {
      if (oled_) {
        currentTelemetry_.clearRuntimeOnly();
        oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extraInfo_);
      }
      lastOledMs_ = now;
    }
  }
}

void ModeManager::resetFailsafe() {
  failsafeActive_ = false;
  readyDisplayed_ = false;
  lastCommandTimeMs_ = nowFn_();
}

void ModeManager::setNowProvider(NowFn nowFn) {
  nowFn_ = nowFn ? nowFn : defaultNow;
}

void ModeManager::setSpeed(int newSpeed) {
  if (newSpeed < static_cast<int>(MIN_SPEED)) newSpeed = MIN_SPEED;
  if (newSpeed > static_cast<int>(MAX_SPEED)) newSpeed = MAX_SPEED;
  speed_ = static_cast<uint16_t>(newSpeed);
  scheduleModeSpeedPersist();
  snprintf(statusText_, STATUS_TEXT_LEN, "Speed set %d", newSpeed);
  uint32_t now = nowFn_();
  if (now - lastOledMs_ >= OLED_MIN_INTERVAL_MS) {
    if (oled_) {
      currentTelemetry_.clearRuntimeOnly();
      if (currentMode_ == Mode::AUTO) buildAndSendExtraBuf();
      else oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extraInfo_);
    }
    lastOledMs_ = now;
  }
}

void ModeManager::setModeFromString(const char* modeStr) {
  if (!modeStr) return;
  char tmp[48];
  strncpy(tmp, modeStr, sizeof(tmp) - 1);
  tmp[sizeof(tmp) - 1] = '\0';
  trimWhitespace(tmp);
  for (char* p = tmp; *p; ++p) *p = toupper((unsigned char)*p);

  if (strcmp(tmp, "BT") == 0) { setMode(Mode::BT); return; }
  if (strcmp(tmp, "ESP_SER") == 0) { setMode(Mode::SERVER); return; }
  if (strcmp(tmp, "PATH") == 0) { setMode(Mode::PATH); return; }
  if (strcmp(tmp, "OBS_US") == 0) { setMode(Mode::OBS_US); return; }
  if (strcmp(tmp, "OBS_IR") == 0) { setMode(Mode::OBS_IR); return; }
  if (strcmp(tmp, "MAN") == 0) { setMode(Mode::MANUAL); return; }
  if (strcmp(tmp, "AUTO") == 0) { setMode(Mode::AUTO); return; }
  if (strcmp(tmp, "ESP_CLI") == 0) { setMode(Mode::CLIENT); return; }
  if (strcmp(tmp, "2WD1M") == 0) { setMode(Mode::M2WD1M); return; }

  snprintf(statusText_, STATUS_TEXT_LEN, "Unknown mode: %s", modeStr);
  if (oled_) oled_->draw(statusText_, speed_, isConnectedNow(), modeToString(currentMode_), extraInfo_);
}
