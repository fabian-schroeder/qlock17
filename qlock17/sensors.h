// Treiber für DS3231 (Uhr) und APDS-9960 (Gesten), beide am I2C-Bus (SDA = GPIO4, SCL = GPIO5).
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

namespace Bus {
constexpr uint8_t PIN_SDA = 4, PIN_SCL = 5;
inline bool swapped = false;   // true: SDA und SCL sind an der Uhr vertauscht angeschlossen

inline void begin(bool swap) {
  swapped = swap;
  Wire.begin(swap ? PIN_SCL : PIN_SDA, swap ? PIN_SDA : PIN_SCL);
  Wire.setClock(100000);       // langsam, weil die Kabel in der Uhr lang sind
  Wire.status();               // befreit einen hängenden Bus
}

inline bool ping(uint8_t dev) {
  Wire.beginTransmission(dev);
  return Wire.endTransmission() == 0;
}

// Zieht eine Leitung kurz auf 0 und schaut, ob sie von selbst wieder auf 3,3 V geht.
// Das tut sie nur, wenn die Pull-up-Widerstände der Sensorboards Strom haben.
inline const char* lineState(uint8_t pin) {
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
  delayMicroseconds(20);
  pinMode(pin, INPUT);
  delay(2);
  if (digitalRead(pin)) return "ok";
  pinMode(pin, INPUT_PULLUP);
  delay(2);
  const bool up = digitalRead(pin);
  pinMode(pin, INPUT);
  return up ? "offen (Sensoren nicht verbunden oder ohne Strom)"
            : "dauerhaft 0 V (Kurzschluss oder Sensor ohne Strom)";
}

inline void scan(bool swap) {
  begin(swap);
  Serial.printf_P(PSTR("  %s:"), swap ? "SDA/SCL vertauscht" : "SDA=4, SCL=5");
  int found = 0;
  for (uint8_t a = 8; a < 0x78; a++)
    if (ping(a)) {
      found++;
      Serial.printf_P(PSTR(" 0x%02X%s"), a, a == 0x68 ? " (DS3231)" : a == 0x39 ? " (Gestensensor)"
                                   : a == 0x57 ? " (Speicher auf dem Uhrenmodul)" : "");
    }
  Serial.println(found ? "" : " nichts gefunden");
}

// Ausführliche Prüfung für den Testmodus
inline void diagnose() {
  const bool before = swapped;
  Serial.println(F("I2C-Pruefung:"));
  Serial.printf_P(PSTR("  Pin 4 (SDA): %s\n"), lineState(PIN_SDA));
  Serial.printf_P(PSTR("  Pin 5 (SCL): %s\n"), lineState(PIN_SCL));
  scan(false);
  scan(true);
  begin(before);
}
}  // namespace Bus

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

inline bool present() { return Bus::ping(ADDR); }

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
// Leert den Speicher und startet die Gestenmessung einmal von Hand. Spiegelt die Frontscheibe,
// läuft sie weiter und der Ruhepegel wird sofort gelernt, sonst schaltet der Sensor sie ab.
inline void clearFifo() {
  i2cWrite(ADDR, 0xAB, 0x04);
  i2cWrite(ADDR, 0xAB, 0x01);
}

constexpr uint8_t ENABLED = 0x4D;   // an: Strom, Näherung, Pause, Gesten

// false auch dann, wenn der Sensor kurz ohne Strom war und seine Einstellungen verloren hat
inline bool ready() {
  uint8_t v;
  return i2cRead(ADDR, 0x80, &v, 1) && v == ENABLED;
}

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
    {0xA0, 30},     // GPENTH: ab hier beginnt eine Geste
    {0xA1, 20},     // GEXTH: darunter endet sie
    {0xA2, 0x40},   // GCONF1
    {0xA3, 0x41},   // GCONF2: Verstärkung 4x, 100 mA, 2,8 ms Pause
    {0xA4, 0}, {0xA5, 0}, {0xA7, 0}, {0xA9, 0},   // Offsets
    {0xA6, 0xC9},   // GPULSE: 32 us, 10 Pulse
    {0xAA, 0x00},   // GCONF3: alle vier Fotodioden
    {0xAB, 0x04},   // GCONF4: Speicher leeren
    {0x80, ENABLED},
  };
  for (auto& s : setup)
    if (!i2cWrite(ADDR, s[0], s[1])) return false;
  clearFifo();
  return true;
}

// Liest bis zu 8 Messwerte (je 4 Byte: oben, unten, links, rechts). Rückgabe: Anzahl
inline uint8_t readFifo(uint8_t* buf) {
  uint8_t st[2];
  if (!i2cRead(ADDR, 0xAE, st, 2) || !(st[1] & 1)) return 0;
  const uint8_t n = st[0] > 8 ? 8 : st[0];
  return n && i2cRead(ADDR, 0xFC, buf, n * 4) ? n : 0;
}
}  // namespace Apds
