#include "BluetoothComm.h"
#include "Config.h"
#include <BluetoothSerial.h>
#include <ctype.h>

static BluetoothSerial SerialBT; // local instance used by the wrapper

// Minimum interval between connection prints
static constexpr unsigned long CONNECT_PRINT_MIN_MS = 2000;
static constexpr unsigned long MIN_EFFECTIVE_READ_MS = 20;
static constexpr unsigned long INTER_CHAR_TIMEOUT_MS = 60;

bool BluetoothComm::begin() {
  bool ok = SerialBT.begin(BT_DEVICE_NAME);
  if (ok) {
    // Fixed PIN so legacy pairing requests are answered automatically instead of
    // replying with an empty PIN (which makes authentication fail on the peer).
    if (!SerialBT.setPin(BT_PAIR_PIN, BT_PAIR_PIN_LEN)) {
      Serial.println("[BT] Warning: could not set pairing PIN");
    }
  }
  String addr = SerialBT.getBtAddressString();
  if (addr.length()) {
    Serial.printf("Bluetooth started as: %s\n", BT_DEVICE_NAME);
    Serial.printf("Bluetooth MAC: %s\n", addr.c_str());
  } else {
    Serial.printf("Bluetooth started (no MAC available)\n");
  }
  lastActivityMs = millis();
  return ok;
}

// Last-resort recovery (used only by the prolonged-disconnect watchdog in the .ino).
// Throttled to once per 60s; a failed re-init (controller/bluedroid can get wedged
// after end()) escalates to a full reboot, which is the only guaranteed recovery.
void BluetoothComm::restart() {
  static unsigned long lastRestartMs = 0;
  unsigned long now = millis();
  if (now - lastRestartMs < 60000) {
    Serial.println("[BT] Restart throttled (last restart < 60s ago)");
    return;
  }
  lastRestartMs = now;
  Serial.println("[BT] restart requested");
  SerialBT.end();
  delay(80);
  if (!SerialBT.begin(BT_DEVICE_NAME)) {
    Serial.println("[BT] FATAL: BT re-init failed - rebooting to recover");
    delay(500);
    ESP.restart();
  }
  lastActivityMs = millis();
}

size_t BluetoothComm::available() {
  return static_cast<size_t>(SerialBT.available());
}

int BluetoothComm::read() {
  int c = SerialBT.read();
  if (c >= 0) lastActivityMs = millis();
  return c;
}

int BluetoothComm::peek() {
  return SerialBT.peek();
}

size_t BluetoothComm::readBytes(char* buf, size_t len, unsigned long timeoutMs) {
  if (!buf || len == 0) return 0;

  unsigned long effectiveTimeout = timeoutMs;
  if (effectiveTimeout == 0 || effectiveTimeout < MIN_EFFECTIVE_READ_MS) effectiveTimeout = MIN_EFFECTIVE_READ_MS;

  size_t idx = 0;
  unsigned long start = millis();
  unsigned long lastCharTime = start;

  while ((millis() - start) < effectiveTimeout && idx < len - 1) {
    int avail = SerialBT.available();
    if (avail > 0) {
      int ch = SerialBT.read();
      if (ch < 0) continue;
      buf[idx++] = static_cast<char>(ch);
      lastActivityMs = millis();
      lastCharTime = millis();
      if (ch == '\n') break;
    } else {
      if (idx > 0) {
        if ((millis() - lastCharTime) > INTER_CHAR_TIMEOUT_MS) break;
      }
      yield();
    }
  }

  while (idx > 0 && (buf[idx - 1] == '\n' || buf[idx - 1] == '\r' || isspace((unsigned char)buf[idx - 1]))) --idx;
  buf[idx] = '\0';
  return idx;
}

size_t BluetoothComm::readLine(char* outBuf, size_t outLen, unsigned long timeoutMs) {
  return readBytes(outBuf, outLen, timeoutMs);
}

String BluetoothComm::readCommandString() {
  char buf[256];
  unsigned long timeout = (BT_READ_TIMEOUT_MS < MIN_EFFECTIVE_READ_MS) ? MIN_EFFECTIVE_READ_MS : BT_READ_TIMEOUT_MS;
  size_t n = readLine(buf, sizeof(buf), timeout);
  if (n == 0) return String();
  return String(buf);
}

size_t BluetoothComm::write(const char* buf, size_t len) {
  if (!buf || len == 0) return 0;
  size_t n = SerialBT.write(reinterpret_cast<const uint8_t*>(buf), static_cast<size_t>(len));
  if (n > 0) lastActivityMs = millis();
  return n;
}

bool BluetoothComm::send(const char* msg) {
  if (!msg) return false;
  size_t n = write(msg, strlen(msg));
  return n > 0;
}

void BluetoothComm::sendString(const String& msg) {
  if (msg.length() == 0) return;
  send(msg.c_str());
}

void BluetoothComm::flush() {
  SerialBT.flush();
}

bool BluetoothComm::connected() {
  bool c = SerialBT.hasClient();
  static unsigned long lastPrint = 0;
  unsigned long now = millis();
  static bool lastState = false;

  if (c != lastState) {
    if (now - lastPrint > CONNECT_PRINT_MIN_MS) {
      if (c) Serial.println("Client connected!");
      else Serial.println("Client disconnected!");
      lastPrint = now;
    }
    lastState = c;
  }

  // NOTE: No self-restart here on purpose. Tearing down the whole BT stack
  // (end() -> bluedroid disable/deinit + controller stop, then begin() re-init)
  // from a polled status function fights inbound connection attempts and can
  // wedge classic BT until reboot. Recovery is left to the 2-minute watchdog in
  // the .ino (maybeCheckSupplyAndBTWatchdog -> restart(), throttled + reboot
  // fallback), and the remote handles reconnection itself.

  return c;
}

bool BluetoothComm::isActive() {
  return connected() && (millis() - lastActivityMs < 5000);
}

void BluetoothComm::toUpperCopyBuf(const char* src, char* dst, size_t dstLen) {
  if (!dst || dstLen == 0) return;
  if (!src) { dst[0] = '\0'; return; }
  size_t i = 0;
  while (src[i] && i < dstLen - 1) {
    dst[i] = (char)toupper((unsigned char)src[i]);
    ++i;
  }
  dst[i] = '\0';
}

CommandType BluetoothComm::parseCommand(const String& raw) {
  char buf[64];
  toUpperCopyBuf(raw.c_str(), buf, sizeof(buf));
  if (buf[0] == '\0') return CMD_NONE;
  if (strcmp(buf, "F") == 0 || strcmp(buf, "FORWARD") == 0) return CMD_FORWARD;
  if (strcmp(buf, "B") == 0 || strcmp(buf, "BACKWARD") == 0) return CMD_BACKWARD;
  if (strcmp(buf, "L") == 0 || strcmp(buf, "LEFT") == 0) return CMD_LEFT;
  if (strcmp(buf, "R") == 0 || strcmp(buf, "RIGHT") == 0) return CMD_RIGHT;
  if (strcmp(buf, "S") == 0 || strcmp(buf, "STOP") == 0) return CMD_STOP;
  if (strncmp(buf, "SPD", 3) == 0) return CMD_SPEED;
  return CMD_NONE;
}

ModeType BluetoothComm::parseMode(const String& raw) {
  char buf[64];
  toUpperCopyBuf(raw.c_str(), buf, sizeof(buf));
  if (strcmp(buf, "BT") == 0) return MODE_BT;
  if (strcmp(buf, "ESP_SER") == 0 || strcmp(buf, "SERVER") == 0) return MODE_ESPSERVER;
  if (strcmp(buf, "PATH") == 0) return MODE_PATH;
  if (strcmp(buf, "OBS_US") == 0) return MODE_OBS_US;
  if (strcmp(buf, "MAN") == 0) return MODE_MANUAL;
  if (strcmp(buf, "AUTO") == 0) return MODE_AUTO;
  if (strcmp(buf, "ESP_CLI") == 0 || strcmp(buf, "CLIENT") == 0) return MODE_ESPCLIENT;
  return MODE_NONE;
}

String BluetoothComm::getAddressString() {
  return SerialBT.getBtAddressString();
}
