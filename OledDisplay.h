#pragma once

#include "Config.h"
#include <Arduino.h>
#include <U8g2lib.h>

#define SCREEN_W 128
#define SCREEN_H 64
#define TOP_MARGIN 2
#define BOTTOM_MARGIN 2
#define LEFT_MARGIN 4
#define RIGHT_MARGIN 4

class OledDisplay {
public:
  virtual bool begin() = 0;
  virtual void draw(const char* status, int speed, bool connected, const char* mode, const char* extraInfo) = 0;
  virtual void draw(const String& status, int speed, bool connected, const String& mode, const String& extraInfo) = 0;
  // 2026-09-15 (T-18): push registry truth so stub/WIP frames render correctly.
  // The OLED also uses the display name from `modeToken` for dashboard selection,
  // so the token must match the ModeManager displayName (e.g. "4WD4M").
  virtual void setModeContext(const char* modeToken, bool stub, bool wip,
                              bool hasDriveDashboard) {}
  virtual void sleep() = 0;
  virtual void wake() = 0;
  virtual ~OledDisplay() = default;
};

class Oled_1_3 : public OledDisplay {
public:
  static constexpr int STATUS_BUF_LEN = static_cast<int>(STATUS_TEXT_LEN);
  static constexpr int MODE_BUF_LEN   = 32;
  static constexpr int EXTRA_BUF_LEN  = static_cast<int>(EXTRA_INFO_LEN);

  Oled_1_3();
  ~Oled_1_3() override;

  bool begin() override;
  void draw(const char* status, int speed, bool connected, const char* mode, const char* extraInfo) override;
  void draw(const String& status, int speed, bool connected, const String& mode, const String& extraInfo) override;
  void setModeContext(const char* modeToken, bool stub, bool wip,
                      bool hasDriveDashboard) override;
  void sleep() override;
  void wake() override;

private:
  void redrawNow(int speed, bool connected);
  void safeCopy(char* dst, size_t dstLen, const char* src);

  void parseExtraLocal(const char* extra, float &kp, float &ki, float &kd,
                       int &outVal, float &offVal, int &pct, int &obsVal, int &fsVal, int &spdVal,
                       int &steerVal);

  char statusBuf[STATUS_BUF_LEN];
  char modeBuf[MODE_BUF_LEN];
  char extraBuf[EXTRA_BUF_LEN];
  U8G2* u8g2;
  uint32_t lastDrawMs;
  bool isSleeping;
  uint32_t minDrawIntervalMs;
  // T-18 / 2026-09-15 (copy wireless): stub/WIP frame rendering.
  // modeBuf now holds the display name from ModeManager; these booleans come
  // from the registry via setModeContext (not recomputed on the OLED).
  bool modeIsStub_;
  bool modeIsWip_;
  bool hasDriveDashboard_;
};
