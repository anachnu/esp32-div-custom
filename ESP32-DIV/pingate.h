#pragma once

// Sentinel boot PIN gate: first run configures a 5-digit PIN (stored hashed
// on the SD settings file), later boots require it. Not tamper-proof: anyone
// with flash/SD read access can bypass or re-flash — this is a lock screen,
// not secure storage.

#include <Arduino.h>
#include "SettingsStore.h"
#include "Touchscreen.h"
#include "utils.h"
#include "shared.h"

namespace PinGate {

constexpr int PIN_LEN = 5;
// shortcut: FNV-1a of digits, not a stretch-hashed secret — upgrade to
// PBKDF-ish if the device ever protects money or personal data.
inline uint32_t hashPin(const char* digits) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < PIN_LEN; i++) {
    h ^= (uint8_t)digits[i];
    h *= 16777619u;
  }
  return h;
}

struct Pad {
  FeatureUI::Button btns[12];
  char keys[12];
};

inline void layoutPad(Pad& p) {
  const int w = 62, h = 34, gx = 11, gy = 7;
  const int x0 = (240 - 3 * w - 2 * gx) / 2;
  const int y0 = 78;
  static const char* kLabels[12] = {"1","2","3","4","5","6","7","8","9","DEL","0","OK"};
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 3; c++) {
      const int idx = r * 3 + c;
      p.keys[idx] = (idx == 9) ? '<' : (idx == 11) ? 'O' : kLabels[idx][0];
      p.btns[idx] = {x0 + c * (w + gx), y0 + r * (h + gy), w, h,
                     kLabels[idx], FeatureUI::ButtonStyle::Secondary, false};
    }
  }
  p.btns[11].style = FeatureUI::ButtonStyle::Primary;
}

inline void drawDots(int n, bool confirmPhase) {
  tft.fillRect(0, 30, 240, 26, UI_BG);
  for (int i = 0; i < PIN_LEN; i++) {
    const int x = 120 - (PIN_LEN * 24 - 16) / 2 + i * 24;
    if (i < n) {
      tft.fillCircle(x, 43, 7, UI_ICON);
    } else {
      tft.drawCircle(x, 43, 7, UI_LINE);
    }
  }
  (void)confirmPhase;
}

inline void drawScreen(const char* title, int dots, bool confirmPhase) {
  tft.fillScreen(UI_BG);
  tft.setTextColor(UI_TEXT, UI_BG);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(title, 120, 12, 2);
  tft.setTextColor(UI_DIM_TEXT, UI_BG);
  tft.drawString(confirmPhase ? "repeat the PIN" : "5 digits, touch keypad", 120, 58, 1);
  drawDots(dots, confirmPhase);
}

// collect exactly 5 digits (or DEL). Returns false when pad hit nothing new.
inline void collectDigits(char* out) {
  Pad p;
  layoutPad(p);
  for (auto& b : p.btns) {
    FeatureUI::drawButton(b, false);
  }
  int n = 0;
  while (true) {
    int x, y;
    if (!readTouchXY(x, y)) {
      delay(20);
      continue;
    }
    const int idx = FeatureUI::hit(p.btns, 12, x, y);
    if (idx < 0) {
      delay(20);
      continue;
    }
    if (p.keys[idx] == '<') {
      if (n > 0) {
        n--;
        drawDots(n, false);
      }
    } else if (n < PIN_LEN && p.keys[idx] != 'O') {
      out[n] = p.keys[idx];
      n++;
      drawDots(n, false);
      FeatureUI::drawButton(p.btns[idx], true);
      delay(120);
      FeatureUI::drawButton(p.btns[idx], false);
    } else if (p.keys[idx] == 'O' && n == PIN_LEN) {
      drawDots(n, false);
      FeatureUI::drawButton(p.btns[idx], true);
      delay(120);
      break;
    }
    // wait for release so one tap = one digit
    int rx, ry;
    while (readTouchXY(rx, ry)) {
      delay(10);
    }
    if (n == PIN_LEN) {
      delay(150);
      break;
    }
  }
  out[PIN_LEN] = '\0';
}

inline void askPin(const char* title, char* digits, bool confirmPhase) {
  drawScreen(title, 0, confirmPhase);
  collectDigits(digits);
}

inline void lockout(int seconds) {
  unsigned long end = millis() + seconds * 1000UL;
  while (millis() < end) {
    tft.fillScreen(UI_BG);
    tft.setTextColor(UI_TEXT, UI_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("TOO MANY ATTEMPTS", 120, 120, 2);
    tft.setTextColor(UI_DIM_TEXT, UI_BG);
    char buf[32];
    snprintf(buf, sizeof(buf), "locked for %d s", (int)((end - millis()) / 1000) + 1);
    tft.drawString(buf, 120, 150, 2);
    delay(500);
  }
}

inline void createPin() {
  char pin1[PIN_LEN + 1], pin2[PIN_LEN + 1];
  while (true) {
    askPin("Create PIN", pin1, false);
    askPin("Confirm PIN", pin2, true);
    if (memcmp(pin1, pin2, PIN_LEN) == 0) {
      break;
    }
    drawScreen("PIN mismatch - tap to retry", 0, false);
    int rx, ry;
    while (!readTouchXY(rx, ry)) {
      delay(20);
    }
  }
  auto& s = settings();
  s.pinConfigured = true;
  s.pinHash = hashPin(pin1);
  const bool saved = settingsSave();
  drawScreen(saved ? "PIN saved" : "no SD - PIN not saved", PIN_LEN, false);
  delay(1600);
}

inline void unlockLoop() {
  auto& s = settings();
  char pin[PIN_LEN + 1];
  int fails = 0;
  while (true) {
    drawScreen("Enter PIN", 0, false);
    collectDigits(pin);
    if (hashPin(pin) == s.pinHash) {
      return;
    }
    fails++;
    drawScreen("Wrong PIN", 0, false);
    delay(1200);
    if (fails >= 3) {
      lockout(30);
      fails = 0;
    }
  }
}

inline void pinGateUnlock() {
  if (!settings().pinConfigured) {
    createPin();
  } else {
    unlockLoop();
  }
}

}  // namespace PinGate
