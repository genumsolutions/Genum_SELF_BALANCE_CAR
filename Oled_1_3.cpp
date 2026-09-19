// Oled_1_3.cpp
#include "OledDisplay.h"
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>

Oled_1_3::Oled_1_3() {
  statusBuf[0] = '\0';
  modeBuf[0] = '\0';
  extraBuf[0] = '\0';
  u8g2 = nullptr;
  lastDrawMs = 0;
  isSleeping = false;
  minDrawIntervalMs = static_cast<uint32_t>(OLED_MIN_INTERVAL_MS);
  modeIsStub_ = false;
  modeIsWip_ = false;
  hasDriveDashboard_ = false;
}

Oled_1_3::~Oled_1_3() {
  if (u8g2) {
    delete u8g2;
    u8g2 = nullptr;
  }
}

bool Oled_1_3::begin() {
  if (u8g2) return true;

  u8g2 = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
  if (!u8g2) return false;

  u8g2->begin();
  u8g2->enableUTF8Print();

  // SB-10/R-17: boot splash = the FLEET standard (mirrors Genum_REMOTE_ESP32
  // initUI + Genum_WIRELESS_CAR v1.7.7+): three clean centered lines on the
  // framed screen — name (7x13B, y24) · v<VERSION> (6x10, y40) · vendor
  // (5x7, y56). Same fonts, same baselines as the remote's greeting so every
  // GENUM car + remote boots with one identical identity screen.
  u8g2->clearBuffer();
  u8g2->setDrawColor(1);

  u8g2->setFont(u8g2_font_7x13B_tr);
  int w = u8g2->getDisplayWidth();
  const char* l1 = FW_NAME;
  const char* l3 = FW_VENDOR;
  u8g2->drawStr((w - u8g2->getStrWidth(l1)) / 2, 24, l1);
  u8g2->setFont(u8g2_font_6x10_tf);
  char verBuf[40];
  snprintf(verBuf, sizeof(verBuf), "v%s", FW_VERSION);
  u8g2->drawStr((w - u8g2->getStrWidth(verBuf)) / 2, 40, verBuf);
  u8g2->setFont(u8g2_font_5x7_tr);
  u8g2->drawStr((w - u8g2->getStrWidth(l3)) / 2, 56, l3);
  u8g2->sendBuffer();
  delay(1400);

  u8g2->clearBuffer();
  u8g2->setDrawColor(1);
  u8g2->drawFrame(0, 0, SCREEN_W, SCREEN_H);
  u8g2->sendBuffer();

  lastDrawMs = millis();
  isSleeping = false;
  return true;
}

void Oled_1_3::safeCopy(char* dst, size_t dstLen, const char* src) {
  if (!dst || dstLen == 0) return;
  if (!src) { dst[0] = '\0'; return; }
  strncpy(dst, src, dstLen - 1);
  dst[dstLen - 1] = '\0';
}

void Oled_1_3::parseExtraLocal(const char* extra, float &kp, float &ki, float &kd,
                               int &outVal, float &offVal, int &pct, int &obsVal, int &fsVal, int &spdVal,
                               int &steerVal) {
  kp = ki = kd = 0.0f;
  outVal = -1;
  offVal = 0.0f;
  pct = -1;
  obsVal = 0;
  fsVal = 0;
  spdVal = -1;
  steerVal = 90;
  if (!extra || extra[0] == '\0') return;

  char tmp[EXTRA_BUF_LEN];
  strncpy(tmp, extra, sizeof(tmp) - 1);
  tmp[sizeof(tmp) - 1] = '\0';

  char* saveptr = nullptr;
  char* tok = strtok_r(tmp, ",; \t", &saveptr);
  while (tok) {
    while (*tok == ' ') ++tok;
    if (strncasecmp(tok, "Kp=", 3) == 0) kp = atof(tok + 3);
    else if (strncasecmp(tok, "Ki=", 3) == 0) ki = atof(tok + 3);
    else if (strncasecmp(tok, "Kd=", 3) == 0) kd = atof(tok + 3);
    else if (strncasecmp(tok, "OUT=", 4) == 0) outVal = atoi(tok + 4);
    else if (strncasecmp(tok, "OFF=", 4) == 0) offVal = atof(tok + 4);
    else if (strncasecmp(tok, "OBS=", 4) == 0) obsVal = atoi(tok + 4);
    else if (strncasecmp(tok, "FS=", 3) == 0) fsVal = atoi(tok + 3);
    else if (strncasecmp(tok, "SPD=", 4) == 0) spdVal = atoi(tok + 4);
    else if (strncasecmp(tok, "STEER=", 6) == 0) steerVal = atoi(tok + 6);
    else if (strchr(tok, '=') == nullptr) {
      // R-20: generic 0..100 fallback ONLY for bare tokens (legacy extra
      // shapes). Keyed values like TRIM=0 / MSTEER=0 used to be mis-parsed
      // here into the connection-strength gauge, thrashing the signal bars
      // on every STATE tick.
      int v = atoi(tok);
      if (v >= 0 && v <= 100) pct = v;
    }
    tok = strtok_r(nullptr, ",; \t", &saveptr);
  }
}

void Oled_1_3::redrawNow(int speed, bool connected) {
  if (!u8g2) return;

  u8g2->clearBuffer();
  u8g2->setDrawColor(1);
  u8g2->drawFrame(0, 0, SCREEN_W, SCREEN_H);

  const uint8_t* fontH1 = u8g2_font_6x13B_tr;
  const uint8_t* fontH2 = u8g2_font_6x10_tr;
  const uint8_t* fontBody = u8g2_font_5x8_tr;

  u8g2->setFont(fontH1);
  int h1H = u8g2->getMaxCharHeight();
  u8g2->setFont(fontH2);
  int h2H = u8g2->getMaxCharHeight();
  u8g2->setFont(fontBody);
  int bodyH = u8g2->getMaxCharHeight();

  const int usableTop = TOP_MARGIN;
  const int usableBottom = SCREEN_H - BOTTOM_MARGIN;
  const int usableW = SCREEN_W - LEFT_MARGIN - RIGHT_MARGIN;

  // R-18 (owner 2026-09-18: 4-row screens overflow the bottom border, AUTO
  // worst): usable body height is 33 px but 4 body rows (5x8) + forced gaps
  // need ~35 px, and the old shift-up clamp ran 1 px short. Tighten the header
  // paddings (row 1 sits 2 px higher, body starts 1 px earlier) so the 4-row
  // grid fits INSIDE the border — last row bottom ≈ y59 vs usableBottom 61.
  int h1Baseline = usableTop + h1H;
  int h2Baseline = h1Baseline + h2H;

  int bodyTop = h2Baseline + 1;
  int bodyBottom = usableBottom - 1;
  int bodyHeight = bodyBottom - bodyTop + 1;

  // R-18: bottom-anchored distribution — the spare space after the 4 rows is
  // COMPUTED, not accumulated: rows may touch (gap 0) rather than overflow.
  // With the tightened headers the band is 34 px for 32 px of text → 2 px
  // top inset, 8 px row pitch, last glyph bottom ≈ y61 vs the border at y63.
  const int bodyLines = 4;
  int totalTextHeight = bodyLines * bodyH;
  int spare = bodyHeight - totalTextHeight;
  if (spare < 0) spare = 0;
  int gapBetween = spare / (bodyLines - 1);
  int topInset = spare - gapBetween * (bodyLines - 1);

  int lineTop[bodyLines];
  int lineBaseline[bodyLines];
  int curY = bodyTop + topInset;
  for (int i = 0; i < bodyLines; ++i) {
    lineTop[i] = curY;
    lineBaseline[i] = lineTop[i] + bodyH;
    curY += bodyH + gapBetween;
  }

  // Header (SB-10: renders the folder-derived project name from metadata.
  // SB-12: width fallback — a longer name drops to 5x8 instead of overrunning)
  u8g2->setFont(fontH1);
  const char* h1Text = FW_NAME;
  int h1W = u8g2->getStrWidth(h1Text);
  if (h1W > usableW) {
    u8g2->setFont(u8g2_font_5x8_tr);
    h1W = u8g2->getStrWidth(h1Text);
  }
  int h1X = (SCREEN_W - h1W) / 2;
  if (h1X < 0) h1X = 0;
  u8g2->drawStr(h1X, h1Baseline, h1Text);
  u8g2->drawHLine(LEFT_MARGIN, h1Baseline + 2, usableW);

  u8g2->setFont(fontH2);
  char h2Buf[MODE_BUF_LEN + 24];
  snprintf(h2Buf, sizeof(h2Buf), "Mode : %s", (modeBuf && modeBuf[0]) ? modeBuf : "");
  int h2W = u8g2->getStrWidth(h2Buf);
  if (h2W > usableW) {
    u8g2->setFont(u8g2_font_5x8_tr);
    h2W = u8g2->getStrWidth(h2Buf);
  }
  int h2X = (SCREEN_W - h2W) / 2;
  if (h2X < 1) h2X = 1;
  u8g2->drawStr(h2X, h2Baseline, h2Buf);
  u8g2->drawHLine(LEFT_MARGIN, h2Baseline + 2, usableW);

  int leftX = LEFT_MARGIN;
  int rightX = LEFT_MARGIN + (usableW * 55) / 100;

  u8g2->setFont(fontBody);

  // Round-3 (SB-11): stub modes always render COMING SOON, WIP modes render
  // WORK IN PROGRESS — regardless of the mode's dashboard layout.
  // The frame+header above are always drawn; this replaces the body only.
  if (modeIsStub_) {
    const char* cs = "COMING SOON";
    u8g2->setFont(u8g2_font_9x18B_tr);
    int csW = u8g2->getStrWidth(cs);
    int csH = u8g2->getMaxCharHeight();
    int csY = bodyTop + (bodyHeight / 2) + (csH / 2);
    if (csW <= usableW && (csY + 1) <= usableBottom) {
      int csX = (SCREEN_W - csW) / 2;
      u8g2->drawStr(csX, csY, cs);
    } else {
      u8g2->setFont(u8g2_font_6x13B_tr);
      csW = u8g2->getStrWidth(cs);
      csH = u8g2->getMaxCharHeight();
      csY = bodyTop + (bodyHeight / 2) + (csH / 2);
      if (csW > usableW || csY > usableBottom) {
        u8g2->setFont(u8g2_font_5x8_tr);
        csW = u8g2->getStrWidth(cs);
        csH = u8g2->getMaxCharHeight();
        csY = bodyTop + (bodyHeight / 2) + (csH / 2);
      }
      int csX = (SCREEN_W - csW) / 2;
      u8g2->drawStr(csX, csY, cs);
    }
    u8g2->sendBuffer();
    return;
  }

  if (modeIsWip_) {
    // SB-11: single-line WIP, fleet cascade — pick the largest font that fits.
    const char* wip = "WORK IN PROGRESS";
    const uint8_t* fonts[3] = { u8g2_font_9x18B_tr, u8g2_font_6x13B_tr, u8g2_font_5x8_tr };
    int wipX = 0, wipY = 0;
    for (int f = 0; f < 3; ++f) {
      u8g2->setFont(fonts[f]);
      int wipW = u8g2->getStrWidth(wip);
      int wipH = u8g2->getMaxCharHeight();
      wipY = bodyTop + (bodyHeight / 2) + (wipH / 2);
      wipX = (SCREEN_W - wipW) / 2;
      if (wipW <= usableW && (wipY + 1) <= usableBottom) break;
    }
    u8g2->drawStr(wipX, wipY, wip);
    u8g2->sendBuffer();
    return;
  }

  // BLUETOOTH / 2WD1M mode view (same layout: status, speed, connection)
  if (strcmp(modeBuf, "4WD4M") == 0 || strcmp(modeBuf, "2WD1M") == 0) {
    char statusDisplay[STATUS_BUF_LEN + 8];
    statusDisplay[0] = '\0';
    if (statusBuf && statusBuf[0]) {
      const char* sc = strchr(statusBuf, ';');
      if (sc) {
        size_t len = sc - statusBuf;
        if (len >= sizeof(statusDisplay)) len = sizeof(statusDisplay) - 1;
        strncpy(statusDisplay, statusBuf, len);
        statusDisplay[len] = '\0';
      } else {
        strncpy(statusDisplay, statusBuf, sizeof(statusDisplay) - 1);
        statusDisplay[sizeof(statusDisplay) - 1] = '\0';
      }
    } else {
      strncpy(statusDisplay, "Idle", sizeof(statusDisplay) - 1);
      statusDisplay[sizeof(statusDisplay) - 1] = '\0';
    }

    int statusW = u8g2->getStrWidth(statusDisplay);
    if (statusW <= usableW) {
      char line2[STATUS_BUF_LEN + 32];
      snprintf(line2, sizeof(line2), "Status : %s", statusDisplay);
      u8g2->drawStr(leftX, lineBaseline[0], line2);
    } else {
      uint32_t t = millis();
      const int scrollPeriodMin = 40;
      const int scrollPeriodMax = 400;
      int scrollPeriod = 120;
      if (scrollPeriod < scrollPeriodMin) scrollPeriod = scrollPeriodMin;
      if (scrollPeriod > scrollPeriodMax) scrollPeriod = scrollPeriodMax;
      int gapPx = 20;
      int totalW = statusW + gapPx;
      if (totalW <= 0) totalW = 1;
      int offset = (int)((t / scrollPeriod) % totalW);
      int x1 = leftX - offset;
      u8g2->drawStr(x1, lineBaseline[0], statusDisplay);
      u8g2->drawStr(x1 + totalW, lineBaseline[0], statusDisplay);
    }

    char line3[32];
    snprintf(line3, sizeof(line3), "Speed  : %d", speed);
    u8g2->drawStr(leftX, lineBaseline[1], line3);

    char line4[40];
    if (strcmp(modeBuf, "2WD1M") == 0) {
      float kp, ki, kd, offVal;
      int outVal, pct;
      int obsVal, fsVal, spdVal, steerVal;
      parseExtraLocal(extraBuf, kp, ki, kd, outVal, offVal, pct, obsVal, fsVal, spdVal, steerVal);
      // Dashboard is identical to BLUETOOTH except this line: steer angle
      // replaces the pure connection text (connection state shown compactly).
      snprintf(line4, sizeof(line4), "Steer : %d  BT:%s", steerVal, connected ? "Y" : "N");
    } else {
      snprintf(line4, sizeof(line4), "BT Connected : %s", connected ? "YES" : "NO");
    }
    u8g2->drawStr(leftX, lineBaseline[2], line4);

    float kp, ki, kd, offVal;
    int outVal, pct;
    int obsVal, fsVal, spdVal, steerVal;
    parseExtraLocal(extraBuf, kp, ki, kd, outVal, offVal, pct, obsVal, fsVal, spdVal, steerVal);
    // R-20 (owner: 4WD4M showed NO signal bar, 2WD1M's thrashed): the bars are
    // a LINK indicator, not a speed/extra gauge. Static 4 bars while connected
    // (SPP has no RSSI; the mis-parsed 0..100 fallback is gone), drawn only in
    // the drive dashboard modes per the fleet rule.
    if (connected) {
      const int maxBars = 4;
      const int barW = 4;
      const int spacing = 2;
      int baseY = bodyBottom - 2;
      int rightBaseX = SCREEN_W - RIGHT_MARGIN - (maxBars * (barW + spacing));
      for (int i = 0; i < maxBars; ++i) {
        int x = rightBaseX + i * (barW + spacing);
        int barH = (i + 1) * 3;
        int y = baseY - barH;
        u8g2->drawFrame(x, y, barW, barH);
        u8g2->drawBox(x, y, barW, barH);
      }
    }

    u8g2->sendBuffer();
    return;
  }

  // AUTONOMOUS mode view
  if (strcmp(modeBuf, "AUTONOMOUS") == 0) {
    float kp, ki, kd, offVal;
    int outVal, pct, obsVal, fsVal, spdVal, steerVal;
    parseExtraLocal(extraBuf, kp, ki, kd, outVal, offVal, pct, obsVal, fsVal, spdVal, steerVal);

    char left0[64], right0[64];
    snprintf(left0, sizeof(left0), "Kp: %.3f", kp);
    snprintf(right0, sizeof(right0), "Ki: %.3f", ki);
    u8g2->drawStr(leftX, lineBaseline[0], left0);
    u8g2->drawStr(rightX, lineBaseline[0], right0);

    char left1[64], right1[64];
    snprintf(left1, sizeof(left1), "Kd: %.3f", kd);
    snprintf(right1, sizeof(right1), "OFF: %.2f\xC2\xB0", offVal);
    u8g2->drawStr(leftX, lineBaseline[1], left1);
    u8g2->drawStr(rightX, lineBaseline[1], right1);

    char angleLine[64];
    float angleVal = 0.0f;
    bool haveAngle = false;
    if (statusBuf && statusBuf[0]) {
      char* endptr = nullptr;
      angleVal = strtof(statusBuf, &endptr);
      if (endptr != statusBuf) haveAngle = true;
    }
    if (haveAngle) {
      snprintf(angleLine, sizeof(angleLine), "Angle : %+0.2f \xC2\xB0", angleVal);
    } else {
      snprintf(angleLine, sizeof(angleLine), "Angle : -- \xC2\xB0");
    }
    int aw = u8g2->getStrWidth(angleLine);
    int ax = (SCREEN_W - aw) / 2;
    if (ax < LEFT_MARGIN) ax = LEFT_MARGIN;

    u8g2->setDrawColor(2);
    u8g2->drawStr(ax, lineBaseline[2], angleLine);
    u8g2->setDrawColor(1);

    char left3[64], right3[64];
    int displaySpeed = (spdVal >= 0) ? spdVal : speed;
    snprintf(left3, sizeof(left3), "Speed: %d", displaySpeed);
    if (outVal >= 0) snprintf(right3, sizeof(right3), "OUT: %03d%%", outVal);
    else snprintf(right3, sizeof(right3), "OUT: ---");
    u8g2->drawStr(leftX, lineBaseline[3], left3);
    u8g2->drawStr(rightX, lineBaseline[3], right3);

    if (obsVal == 1) {
      u8g2->drawStr(leftX, bodyBottom, "OBSTACLE");
    }
    if (fsVal == 1) {
      u8g2->drawStr(rightX, bodyBottom, "FS");
    }

    u8g2->sendBuffer();
    return;
  }

  // Default "coming soon" view
  {
    const char* cs = "COMING SOON";
    u8g2->setFont(u8g2_font_9x18B_tr);
    int csW = u8g2->getStrWidth(cs);
    int csH = u8g2->getMaxCharHeight();
    int csY = bodyTop + (bodyHeight / 2) + (csH / 2);
    if (csW <= usableW && (csY + 1) <= usableBottom) {
      int csX = (SCREEN_W - csW) / 2;
      u8g2->drawStr(csX, csY, cs);
    } else {
      u8g2->setFont(u8g2_font_6x13B_tr);
      csW = u8g2->getStrWidth(cs);
      csH = u8g2->getMaxCharHeight();
      csY = bodyTop + (bodyHeight / 2) + (csH / 2);
      if (csW > usableW || csY > usableBottom) {
        u8g2->setFont(u8g2_font_5x8_tr);
        csW = u8g2->getStrWidth(cs);
        csH = u8g2->getMaxCharHeight();
        csY = bodyTop + (bodyHeight / 2) + (csH / 2);
      }
      int csX = (SCREEN_W - csW) / 2;
      u8g2->drawStr(csX, csY, cs);
    }
    u8g2->sendBuffer();
    return;
  }
}

void Oled_1_3::draw(const char* status, int speed, bool connected, const char* mode, const char* extraInfo) {
  if (!u8g2 || isSleeping) return;
  uint32_t now = millis();

  bool contentChanged = false;
  if (status && strcmp(statusBuf, status) != 0) contentChanged = true;
  if (mode && strcmp(modeBuf, mode) != 0) contentChanged = true;
  if (extraInfo && strcmp(extraBuf, extraInfo) != 0) contentChanged = true;

  safeCopy(statusBuf, STATUS_BUF_LEN, status ? status : "");
  safeCopy(modeBuf, MODE_BUF_LEN, mode ? mode : "");
  safeCopy(extraBuf, EXTRA_BUF_LEN, extraInfo ? extraInfo : "");

  if (now - lastDrawMs < minDrawIntervalMs && !contentChanged) {
    return;
  }

  lastDrawMs = now;
  redrawNow(speed, connected);
}

void Oled_1_3::setModeContext(const char* modeToken, bool stub, bool wip,
                              bool hasDriveDashboard) {
  if (!modeToken) return;
  safeCopy(modeBuf, sizeof(modeBuf), modeToken);
  modeIsStub_ = stub;
  modeIsWip_ = wip;
  hasDriveDashboard_ = hasDriveDashboard;
}

void Oled_1_3::draw(const String& status, int speed, bool connected, const String& mode, const String& extraInfo) {
  draw(status.c_str(), speed, connected, mode.c_str(), extraInfo.length() ? extraInfo.c_str() : nullptr);
}

void Oled_1_3::sleep() {
  if (!u8g2 || isSleeping) return;
  u8g2->setPowerSave(1);
  isSleeping = true;
}

void Oled_1_3::wake() {
  if (!u8g2 || !isSleeping) return;
  u8g2->setPowerSave(0);
  uint32_t start = millis();
  while (millis() - start < 10) yield();
  isSleeping = false;
  // keep last buffers and redraw them instead of forcing zeros
  lastDrawMs = 0;
  redrawNow(0, false);
}
