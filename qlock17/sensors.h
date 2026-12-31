// Treiber für DS3231 (Uhr) und APDS-9960 (Gesten), beide am I2C-Bus (SDA = 4, SCL = 5).
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <time.h>

inline bool i2cWrite(uint8_t dev, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

inline bool i2cRead(uint8_t dev, uint8_t reg, uint8_t* buf, uint8_t len) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(dev, len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

// Tage seit 1970 aus dem Datum (gregorianisch)
inline long daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097L + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468L;
}

// Die DS3231 läuft in UTC. So gibt es bei der Zeitumstellung nichts zu verstellen.
namespace Rtc {
constexpr uint8_t ADDR = 0x68;
inline uint8_t bcd(uint8_t v) { return v / 10 * 16 + v % 10; }
inline uint8_t dec(uint8_t v) { return v / 16 * 10 + v % 16; }

// 0 = keine gültige Zeit (nicht erreichbar oder Batterie war leer)
inline time_t read() {
  uint8_t st, b[7];
  if (!i2cRead(ADDR, 0x0F, &st, 1) || (st & 0x80) || !i2cRead(ADDR, 0x00, b, 7)) return 0;
  const int year = 2000 + dec(b[6]);
  if (year < 2025) return 0;
  return time_t(daysFromCivil(year, dec(b[5] & 0x1F), dec(b[4] & 0x3F))) * 86400 +
         dec(b[2] & 0x3F) * 3600L + dec(b[1] & 0x7F) * 60L + dec(b[0] & 0x7F);
}

inline bool write(time_t t) {
  struct tm u;
  gmtime_r(&t, &u);
  Wire.beginTransmission(ADDR);
  Wire.write(uint8_t(0));
  Wire.write(bcd(u.tm_sec));
  Wire.write(bcd(u.tm_min));
  Wire.write(bcd(u.tm_hour));
  Wire.write(uint8_t(u.tm_wday + 1));
  Wire.write(bcd(u.tm_mday));
  Wire.write(bcd(u.tm_mon + 1));
  Wire.write(bcd(u.tm_year - 100));
  if (Wire.endTransmission() != 0) return false;
  uint8_t st;
  return i2cRead(ADDR, 0x0F, &st, 1) && i2cWrite(ADDR, 0x0F, st & 0x7F);  // "Zeit ungültig" löschen
}
}  // namespace Rtc

namespace Apds {
constexpr uint8_t ADDR = 0x39;

inline bool begin() {
  uint8_t id;
  if (!i2cRead(ADDR, 0x92, &id, 1)) return false;
  static const uint8_t setup[][2] = {
    {0x80, 0x00},   // alles aus
    {0x83, 0xFF},   // WTIME: kürzeste Pause
    {0x8D, 0x60},   // CONFIG1: keine lange Pause
    {0x8E, 0x89},   // PPULSE: 16 us, 10 Pulse
    {0x8F, 0x08},   // CONTROL: LED 100 mA, Näherung 4x
    {0x90, 0x31},   // CONFIG2: LED-Verstärkung 300 %
    {0xA0, 40},     // GPENTH: ab hier beginnt eine Geste
    {0xA1, 30},     // GEXTH: darunter endet sie
    {0xA2, 0x40},   // GCONF1
    {0xA3, 0x41},   // GCONF2: Verstärkung 4x, 100 mA, 2,8 ms Pause
    {0xA4, 0}, {0xA5, 0}, {0xA7, 0}, {0xA9, 0},   // Offsets
    {0xA6, 0xC9},   // GPULSE: 32 us, 10 Pulse
    {0xAA, 0x00},   // GCONF3: alle vier Fotodioden
    {0xAB, 0x04},   // GCONF4: Speicher leeren
    {0x80, 0x4D},   // an: Strom, Näherung, Pause, Gesten
  };
  for (auto& s : setup)
    if (!i2cWrite(ADDR, s[0], s[1])) return false;
  return true;
}

inline void clearFifo() { i2cWrite(ADDR, 0xAB, 0x04); }

// Liest bis zu 8 Messwerte (je 4 Byte: oben, unten, links, rechts). Rückgabe: Anzahl
inline uint8_t readFifo(uint8_t* buf) {
  uint8_t st[2];
  if (!i2cRead(ADDR, 0xAE, st, 2) || !(st[1] & 1)) return 0;
  const uint8_t n = st[0] > 8 ? 8 : st[0];
  return n && i2cRead(ADDR, 0xFC, buf, n * 4) ? n : 0;
}
}  // namespace Apds
