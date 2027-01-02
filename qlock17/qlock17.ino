// qlock17: Wortuhr mit 17x17 LEDs für Adafruit HUZZAH ESP8266
// Bibliotheken: NeoPixelBus (Makuna), ArduinoJson 7 (Benoit Blanchon)
// Einstellungen: config.h, WLAN-Daten: secret.h
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <NeoPixelBus.h>
#include <WiFiClientSecureBearSSL.h>
#include <coredecls.h>
#include <sys/time.h>

#include "config.h"
#include "control.h"
#include "effects.h"
#include "gesture.h"
#include "layout.h"
#include "moon.h"
#include "sensors.h"
#include "weather.h"

#if __has_include("secret.h")
#include "secret.h"
#else
#error "secret.h fehlt: secret.example.h als secret.h kopieren und WLAN-Daten eintragen"
#endif

NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1Ws2812xMethod> strip(LED_COUNT);
Frame timeFrame, weatherFrame, moonFrame;
Frame frame;                    // sichtbares Bild, nach dem Ausschalten das letzte davor
CrossFade timeFade, weatherFade;

BrightnessControl brightnessControl;
PowerSchedule power;
GestureDetector detector;
Weather weather;

bool rtcFound = false, apdsFound = false, haveWeather = false, testMode = false;
volatile bool ntpSynced = false;
uint32_t lastNtpMs = 0, lastRtcMs = 0, weatherMs = 0, nextWeatherMs = 0;
int lightRaw = 0;
float brightness = BRIGHTNESS_MIN;
float fade = 0;                 // weiches Einschalten, 0..1
bool turningOff = false;        // Ausschalt-Animation läuft
uint32_t offStart = 0;
float offImage = 0, offFlash = 0;   // Helligkeiten der Ausschalt-Animation

enum { TIME, WEATHER, MOON };
int screen = TIME;              // gewählter Screen
int offsetNow = 0, offsetFrom = 0;
uint32_t swipeStart = 0, pageStart = 0;

bool timeValid() { return time(nullptr) > 1735689600; }   // nach dem 1.1.2025

void setSystemTime(time_t t) {
  timeval tv = {t, 0};
  settimeofday(&tv, nullptr);
}

// ---------- Sensoren suchen ----------
// Läuft alle 5 Sekunden, damit ein Sensor auch dann erkannt wird, wenn er erst später
// Strom bekommt oder zwischendurch ausfällt.
void checkSensors(bool force = false) {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (!force && (now - last < 5000 || detector.active())) return;
  last = now;
  const bool hadRtc = rtcFound, hadApds = apdsFound;
  rtcFound = Rtc::present();
  apdsFound = Apds::ready() || Apds::begin();
  if (!rtcFound && !apdsFound) {         // nichts da: auch vertauschte Leitungen probieren
    Bus::begin(!Bus::swapped);
    rtcFound = Rtc::present();
    apdsFound = Apds::begin();
    if (!rtcFound && !apdsFound) Bus::begin(false);
    else if (Bus::swapped) Serial.println(F("Hinweis: SDA und SCL sind vertauscht, ich gleiche das aus"));
  }
  if (apdsFound && !hadApds) detector.reset();
  if (rtcFound && !hadRtc) {             // neu gefunden: Zeit abgleichen
    if (lastNtpMs) ntpSynced = true;     // Internetzeit ist schon da, in die DS3231 schreiben
    else if (const time_t t = Rtc::read()) setSystemTime(t);
  }
  if (force || rtcFound != hadRtc || apdsFound != hadApds)
    Serial.printf_P(PSTR("DS3231 %s, Gestensensor %s\n"), rtcFound ? "ok" : "FEHLT",
                  apdsFound ? "ok" : "FEHLT");
}

// ---------- Zeit ----------
void updateClock() {
  const uint32_t now = millis();
  if (ntpSynced) {               // frische Internetzeit in die DS3231 schreiben
    ntpSynced = false;
    lastNtpMs = lastRtcMs = now;
    if (rtcFound) Serial.println(Rtc::write(time(nullptr)) ? F("NTP-Zeit in DS3231 gespeichert")
                                             : F("DS3231 nicht beschreibbar"));
  }
  // Ohne Internet stündlich nach der genaueren DS3231 stellen
  if (rtcFound && now - lastRtcMs > 3600000UL && now - lastNtpMs > 3 * 3600000UL) {
    lastRtcMs = now;
    if (const time_t t = Rtc::read()) setSystemTime(t);
  }
}

// ---------- Wetter ----------
#define WEATHER_URL "https://api.open-meteo.com/v1/forecast?latitude=" WEATHER_LAT \
                    "&longitude=" WEATHER_LON "&timeformat=unixtime"

// Ruft eine Adresse ab und übergibt die Antwort an "parse"
template <typename Parse>
bool httpGet(const __FlashStringHelper* url, Parse parse) {
  BearSSL::WiFiClientSecure client;
  client.setInsecure();          // öffentliche Wetterdaten, es werden keine Zugangsdaten gesendet
  client.setTimeout(5000);
  HTTPClient http;
  http.setTimeout(5000);
  http.useHTTP10(true);          // erlaubt das direkte Einlesen ohne Zwischenspeicher
  if (!http.begin(client, url)) return false;
  const int status = http.GET();
  const bool ok = status == HTTP_CODE_OK && parse(http.getStream());
  http.end();
  if (!ok) Serial.printf_P(PSTR("Wetterabruf fehlgeschlagen, HTTP %d\n"), status);
  return ok;
}

bool fetchWeather() {
  Weather w;
  if (!httpGet(F(WEATHER_URL "&current=temperature_2m,weather_code,is_day,visibility"
                 "&hourly=precipitation_probability,weather_code&forecast_hours=6"),
               [&](Stream& in) { return parseWeather(in, time(nullptr), w); }))
    return false;
  // Der DWD liefert seit Ende November 2026 keine Sichtweite mehr. Fehlt sie, kommt sie
  // vom europäischen Modell ECMWF. Gebraucht wird sie nur bei trockenem Wetter ohne Nebel.
  if (w.visibility < 0 && w.code < 45)
    httpGet(F(WEATHER_URL "&models=ecmwf_ifs&hourly=visibility&forecast_hours=1"), [&](Stream& in) {
      w.visibility = parseVisibility(in);
      return w.visibility >= 0;
    });
  weather = w;
  Serial.printf_P(PSTR("Wetter: %d Grad, Code %d, Sicht %d m, Hinweis %d (Code %d)\n"), w.temperature, w.code,
                int(w.visibility), w.hint, w.hintCode);
  return true;
}

void updateWeather() {
  const uint32_t now = millis();
  if (int32_t(now - nextWeatherMs) < 0 || WiFi.status() != WL_CONNECTED || !timeValid()) return;
  if (turningOff || timeFade.active() || weatherFade.active()) return;   // Übergänge nicht stören
  if (detector.active() || offsetNow != screen * N) return;              // Wischen auch nicht
  const bool ok = fetchWeather();
  if (ok) { haveWeather = true; weatherMs = millis(); }
  nextWeatherMs = millis() + (ok ? WEATHER_INTERVAL_MIN * 60000UL : 60000UL);
  if (apdsFound) { Apds::clearFifo(); detector.reset(); }
}

// ---------- Gesten ----------
void handleGesture(Gesture g) {
  if (g != Gesture::None || detector.finished)   // eine Zeile je Bewegung, auch wenn nichts erkannt wurde
    Serial.printf_P(PSTR("Geste: %s%s%s | %u ms, %d Werte, Pegel %d (Ruhe %d), x=%.1f y=%.1f\n"), gestureName(g),
                  *detector.note ? ", " : "", detector.note, unsigned(detector.duration), detector.count,
                  detector.peak, detector.base, detector.x, detector.y);
  if (g == Gesture::None) return;
  if (testMode) {
    if (g != Gesture::Near)
      for (int rot = 0; rot < 360; rot += 90)
        if (direction(detector.x, detector.y, rot) == Gesture::Left &&
            direction(detector.x, detector.y, (rot + 180) % 360) == Gesture::Right &&
            max(fabsf(detector.x), fabsf(detector.y)) == fabsf(rot % 180 ? detector.y : detector.x))
          Serial.printf_P(PSTR("  War das von rechts nach links? Dann GESTURE_ROTATION %d\n"), rot);
    return;
  }
  if (turningOff) return;        // erst fertig ausschalten
  if (g == Gesture::Near) power.on = !power.on;   // gilt bis zum nächsten Schaltpunkt
  if (!power.on) return;
  const int next = constrain(screen + (g == Gesture::Left) - (g == Gesture::Right), TIME, MOON);
  if (next == screen) return;
  screen = next;
  offsetFrom = offsetNow;
  swipeStart = millis();
  if (screen == WEATHER) pageStart = swipeStart;
}

void updateGestures() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (!apdsFound || now - last < 15) return;
  last = now;
  uint8_t buf[32];
  const uint8_t n = Apds::readFifo(buf);
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t* s = buf + i * 4;
    handleGesture(detector.feed(s[0], s[1], s[2], s[3], now));
  }
  handleGesture(detector.finish(now));
}

// ---------- Anzeige ----------
void updateBrightness() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now - last < 100) return;
  lightRaw = analogRead(A0);
  brightness = brightnessControl.update(lightRaw, (now - last) / 1000.0f);
  last = now;
}

// scale: Helligkeit je Spalte, weil beim Wischen zwei Screens zugleich zu sehen sind
void showFrame(const Frame& f, const float scale[N]) {
  const float limit = limitFactor(f, scale);
  for (int c = 0; c < N; c++) {
    const float k = scale[c] * limit;
    for (int r = 0; r < N; r++) {
      const Rgb& p = f.px[r][c];
      const bool black = !(p.r | p.g | p.b);
      strip.SetPixelColor(ledIndex(r, c), black ? RgbColor(0) :
                          RgbColor(uint8_t(p.r * k), uint8_t(p.g * k), uint8_t(p.b * k)));
    }
  }
  strip.Show();
}

// Zeichnet den Mond nur neu, wenn sich etwas geändert haben kann
void updateMoon(float scale, bool haveTime) {
  static uint32_t last = 0;
  static int lastDark = -1;
  const int dark = haveTime ? moonDark(scale) : 0;
  if (dark == lastDark && millis() - last < 60000) return;
  last = millis();
  lastDark = dark;
  if (haveTime) {
    drawMoon(moonFrame, moonAge(time(nullptr)), dark);
  } else {
    moonFrame.clear();
    drawNoData(moonFrame);
  }
}

void drawWeather(Frame& f, bool hintPage) {
  f.clear();
  if (haveWeather && millis() - weatherMs < WEATHER_STALE_MIN * 60000UL) {
    drawTemperature(f, weather.temperature);
    f.words(weatherWords(weather, hintPage), WHITE);
  } else {
    drawNoData(f);
  }
}

void render() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now - last < 12 || !strip.CanShow()) return;
  const float dt = (now - last) / 1000.0f;
  last = now;

  timeFrame.clear();
  const bool haveTime = timeValid();
  if (haveTime) {
    const time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    power.tick(lt.tm_hour);
    timeFrame.words(timeWords(lt.tm_hour, lt.tm_min), WHITE);
  } else {
    timeFrame.set(8, (now / 150) % N, WHITE);     // wandernder Punkt: warte auf die Zeit
  }

  // Beide Wetterbilder bekommen dieselbe Stromgrenze. Sonst würde die Temperatur beim Wechsel
  // zum längeren Hinweis jedes Mal dunkler und wieder heller.
  float weatherScale = brightness;
  const int page = ((now - pageStart) / WEATHER_PAGE_MS) & 1;
  for (int i = 0; i < 2; i++) {
    drawWeather(weatherFrame, i == 0 ? !page : page);
    weatherScale = min(weatherScale, limitScale(weatherFrame, brightness));
  }

  // Nur sichtbare Änderungen überblenden
  const bool off = !power.on || fade == 0;
  timeFade.apply(timeFrame, now, off || !haveTime || offsetNow >= N);
  weatherFade.apply(weatherFrame, now, off || offsetNow == 0 || offsetNow == MOON * N);
  const float moonScale = min(brightness, MOON_MAX);
  updateMoon(moonScale, haveTime);

  const int target = screen * N;
  if (offsetNow != target) {
    const float p = float(now - swipeStart) / SWIPE_MS;
    if (p >= 1) offsetNow = target;
    else offsetNow = offsetFrom + int(lroundf((target - offsetFrom) * p));
  }

  const float scales[SCREENS] = {brightness, weatherScale, moonScale};
  float column[N];
  if (power.on) {
    turningOff = false;
    fade = min(fade + dt * 2, 1.0f);              // in einer halben Sekunde einblenden
    const Frame* const screens[SCREENS] = {&timeFrame, &weatherFrame, &moonFrame};
    compose(frame, screens, offsetNow);
    for (int c = 0; c < N; c++) column[c] = scales[(c + offsetNow) / N] * fade;
    showFrame(frame, column);
    return;
  }
  if (fade > 0) {                                 // gerade ausgeschaltet
    turningOff = true;
    offStart = now;
    offImage = scales[screen] * fade;
    offFlash = min(brightness * fade * 1.5f, 1.0f);   // Blitz etwas heller als die Anzeige
    fade = 0;
  }
  const float p = turningOff ? float(now - offStart) / OFF_MS : 1.0f;
  if (p >= 1) turningOff = false;
  Frame& out = timeFrame;                         // wird nicht gebraucht, solange die Uhr aus ist
  const float scale = crtOff(out, frame, p, offImage, offFlash);
  for (float& c : column) c = scale;
  showFrame(out, column);
}

// ---------- Testmodus ----------
void runTest() {
  static uint32_t last = 0, lastScan = 0;
  if (millis() - last < 1000 || !strip.CanShow()) return;
  last = millis();
  if ((!rtcFound || !apdsFound) && (!lastScan || last - lastScan > 10000)) {
    lastScan = last;
    Bus::diagnose();
  }
  // Reihenfolge direkt im Streifen, ohne Offset-Matrix: Rot, Grün, Blau, Weiß ..., LED 18 gelb
  strip.ClearTo(RgbColor(0));
  strip.SetPixelColor(0, RgbColor(80, 0, 0));
  strip.SetPixelColor(1, RgbColor(0, 80, 0));
  strip.SetPixelColor(2, RgbColor(0, 0, 80));
  for (int i = 3; i < N; i++) strip.SetPixelColor(i, RgbColor(15, 15, 15));
  strip.SetPixelColor(N, RgbColor(80, 50, 0));
  strip.Show();
  const time_t t = time(nullptr);
  struct tm lt;
  localtime_r(&t, &lt);
  Serial.printf_P(PSTR("Licht %4d | Speicher frei %u | Mond %.1f Tage | Gesten-Ruhepegel %d | DS3231 %s | Gestensensor %s | WLAN %s | %02d:%02d:%02d %s\n"), lightRaw, ESP.getFreeHeap(),
                moonAge(t), detector.base,
                rtcFound ? "ok" : "FEHLT", apdsFound ? "ok" : "FEHLT",
                WiFi.status() == WL_CONNECTED ? "ok" : "nein", lt.tm_hour, lt.tm_min, lt.tm_sec,
                timeValid() ? "" : "(Zeit ungueltig)");
}

void setup() {
  Serial.begin(115200);
  Serial.println(F("\nqlock17. Tasten: t = Testmodus, n = normal"));
  strip.Begin();
  strip.ClearTo(RgbColor(0));
  strip.Show();

  settimeofday_cb([](bool fromSntp) { if (fromSntp) ntpSynced = true; });
  configTime(TIMEZONE, NTP_1, NTP_2);
  Bus::begin(false);
  checkSensors(true);            // liest auch die Zeit aus der DS3231

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
  if (Serial.available()) {
    const int c = Serial.read();
    if (c == 't') testMode = true;
    if (c == 'n') testMode = false;
  }
  checkSensors();
  updateClock();
  updateBrightness();
  updateGestures();
  if (testMode) {
    runTest();
  } else {
    render();
    updateWeather();
  }
  delay(1);
}
