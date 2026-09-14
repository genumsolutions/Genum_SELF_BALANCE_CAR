#pragma once

#include <cstddef>
#include <Arduino.h>

/** Command and Mode enums shared across modules */
enum CommandType {
  CMD_NONE = 0,
  CMD_FORWARD,
  CMD_BACKWARD,
  CMD_LEFT,
  CMD_RIGHT,
  CMD_STOP,
  CMD_SPEED
};

enum ModeType {
  MODE_NONE = 0,
  MODE_BT,
  MODE_ESPSERVER,
  MODE_PATH,
  MODE_OBS_US,
  MODE_OBS_IR,
  MODE_MANUAL,
  MODE_AUTO,
  MODE_ESPCLIENT,
  MODE_2WD1M
};

/**
 * Abstract communication interface used by ModeManager and other modules.
 */
class CommInterface {
public:
  virtual bool begin() = 0;
  virtual size_t available() = 0;
  virtual int read() = 0;
  virtual size_t readBytes(char* buf, size_t len, unsigned long timeoutMs = 0) = 0;
  virtual int peek() = 0;
  virtual size_t write(const char* buf, size_t len) = 0;
  virtual bool send(const char* msg) = 0;
  virtual void flush() = 0;
  virtual bool connected() = 0;
  virtual ~CommInterface() = default;
};
