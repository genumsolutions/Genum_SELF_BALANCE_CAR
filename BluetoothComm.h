#pragma once

#include <Arduino.h>
#include "CommInterface.h"

// CommandType and ModeType are expected to be defined in your project (CommInterface.h or similar).
// This header declares the BluetoothComm wrapper used by the rest of the project.

class BluetoothComm : public CommInterface {
public:
  BluetoothComm() : lastActivityMs(0) {}

  // Initialize Bluetooth stack and start advertising/accepting clients
  bool begin();

  // Restart Bluetooth stack (end + begin) to recover stuck states
  void restart();

  // Basic stream-like operations
  size_t available();
  int read();
  int peek();
  size_t readBytes(char* buf, size_t len, unsigned long timeoutMs);
  size_t readLine(char* outBuf, size_t outLen, unsigned long timeoutMs);
  String readCommandString();

  // Write/send helpers
  size_t write(const char* buf, size_t len);
  bool send(const char* msg);
  void sendString(const String& msg);
  void flush();

  // Connection / activity helpers
  bool connected();
  bool isActive();

  // Utility parsing helpers
  void toUpperCopyBuf(const char* src, char* dst, size_t dstLen);
  CommandType parseCommand(const String& raw);
  ModeType parseMode(const String& raw);

  // Return BT address string (if available)
  String getAddressString();

private:
  unsigned long lastActivityMs;
};
