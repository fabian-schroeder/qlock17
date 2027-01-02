// Alle Einstellungen von qlock17. WLAN-Daten stehen NICHT hier, sondern in secret.h
#pragma once

// ---------- LED-Matrix ----------
// Datenleitung: GPIO2 (Pin 2 am HUZZAH). Der Pin steht fest, weil die LEDs über
// die Hardware-Schnittstelle UART1 laufen, die es nur an GPIO2 gibt.

enum Corner { OBEN_LINKS, OBEN_RECHTS, UNTEN_LINKS, UNTEN_RECHTS };
enum Run { WAAGERECHT, SENKRECHT };

// Mit dem Testmodus (Taste t im seriellen Monitor) herausfinden:
#define FIRST_LED_CORNER UNTEN_RECHTS // Ecke mit der ROTEN LED, von vorne gesehen
#define FIRST_RUN        WAAGERECHT   // Richtung von Rot über Grün nach Blau
#define SERPENTINE       true         // Schlangenlinie

// ---------- Strom ----------
#define LED_LIMIT_MA   2000   // Obergrenze nur für die LEDs, Netzteil liefert 3000
#define LED_CHANNEL_MA 20     // je Farbkanal bei voller Helligkeit
#define LED_IDLE_MA    1      // Ruhestrom je LED

// ---------- Helligkeit ----------
// Rohwerte des Sensors (0 bis 1023), im Testmodus ablesbar. Falls dein Sensor bei
// Dunkelheit den größeren Wert liefert, die beiden Zahlen einfach vertauschen.
#define LIGHT_RAW_DARK    70
#define LIGHT_RAW_BRIGHT  500
#define BRIGHTNESS_MIN    0.04f   // im Dunkeln, 1.0 = volle Helligkeit
#define BRIGHTNESS_MAX    0.5f    // bei Tageslicht
#define LIGHT_SMOOTH_S    4.0f    // Mittelung des Messwerts in Sekunden
#define LIGHT_DEADBAND    0.06f   // kleinere Änderungen (6 %) werden ignoriert
#define BRIGHTNESS_GLIDE_S 1.5f   // so weich gleitet die Helligkeit zum neuen Wert

// ---------- Zeitplan ----------
#define OFF_MS   600              // Dauer der Röhrenmonitor-Animation beim Ausschalten
#define HOUR_ON   7
#define HOUR_OFF 22
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"   // Deutschland mit Sommerzeit
#define NTP_1 "de.pool.ntp.org"
#define NTP_2 "pool.ntp.org"

// ---------- Übergänge ----------
#define CHANGE_MS 500             // Überblenden, wenn Wörter oder Temperatur wechseln

// ---------- Wetter ----------
#define WEATHER_LAT "48.137"      // München
#define WEATHER_LON "11.575"
#define WEATHER_INTERVAL_MIN  10
#define WEATHER_STALE_MIN     60  // danach gilt das Wetter als veraltet: zwei Striche
#define RAIN_HINT_PERCENT     50  // ab hier erscheint z. B. REGEN MÖGLICH
#define HINT_HOURS             3  // so weit schaut der Hinweis voraus
#define HAZE_MAX_M          5000  // Sichtweite in Metern: darunter DUNST ...
#define FOG_MAX_M           1000  // ... und darunter NEBEL
#define WEATHER_PAGE_MS     5000  // Wechsel zwischen jetzt und möglich

// ---------- Mond ----------
#define MOON_MAX  0.08f           // höchste Helligkeit je LED. Bei Vollmond leuchten 225 LEDs,
                                  // kleiner stellen, falls einzelne LEDs gelblich werden
#define MOON_DARK 0.10f           // dunkle Seite im Verhältnis zur hellen

// ---------- Gesten ----------
#define GESTURE_ROTATION   0      // 0, 90, 180, 270: Einbaulage, siehe Testmodus
#define GESTURE_SWIPE_MIN  3      // Mindest-Versatz beim Wischen in Prozent, kleiner = empfindlicher
#define GESTURE_NEAR_LEVEL 60     // ab dieser Signalstärke (0-255) gilt die Hand als nah
#define GESTURE_HOLD_MS    500    // so lange nah halten = Annähern
#define SWIPE_MS           400    // Dauer der Wischanimation: 17 Spalten zu je rund 24 ms
