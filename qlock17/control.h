// Helligkeitsregelung und Zeitplan. Ohne Arduino testbar.
#pragma once
#include <math.h>
#include "config.h"

class BrightnessControl {
 public:
  // raw: Messwert, dt: Sekunden seit dem letzten Aufruf. Rückgabe 0..1
  float update(int raw, float dt) {
    float x = float(raw - LIGHT_RAW_DARK) / float(LIGHT_RAW_BRIGHT - LIGHT_RAW_DARK);
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    if (first_) { level_ = held_ = x; out_ = curve(x); first_ = false; }
    level_ += (x - level_) * (1 - expf(-dt / LIGHT_SMOOTH_S));   // Messwert mitteln
    if (fabsf(level_ - held_) > LIGHT_DEADBAND) moving_ = true;  // erst bei echter Änderung
    if (moving_) {
      held_ = level_;
      if (fabsf(x - level_) < LIGHT_DEADBAND / 4) moving_ = false;
    }
    out_ += (curve(held_) - out_) * (1 - expf(-dt / BRIGHTNESS_GLIDE_S));
    return out_;
  }

 private:
  // quadratisch, weil das Auge dunkle Stufen feiner sieht
  static float curve(float x) { return BRIGHTNESS_MIN + (BRIGHTNESS_MAX - BRIGHTNESS_MIN) * x * x; }
  float level_ = 0, held_ = 0, out_ = 0;
  bool first_ = true, moving_ = false;
};

inline bool scheduledOn(int hour) { return hour >= HOUR_ON && hour < HOUR_OFF; }

// Schaltet um 7 und 22 Uhr. Dazwischen gilt die letzte Geste.
class PowerSchedule {
 public:
  bool on = true;
  void tick(int hour) {
    const int s = scheduledOn(hour);
    if (s != last_) { on = s; last_ = s; }
  }
 private:
  int last_ = -1;
};
