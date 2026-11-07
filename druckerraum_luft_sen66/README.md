# Druckerraum-Luftmonitor (ESP32 + SEN66)

Misst die Luftqualität im Raum mit dem 3D-Drucker und zeigt sie auf einem OLED an:
Feinstaub (PM1/2.5/4/10), VOC-Index, NOx-Index, CO₂, Temperatur und Luftfeuchte.
Eine LED-Ampel zeigt den Gesamtstatus (der schlechteste Einzelwert zählt).

## Hardware

| Teil | Hinweis |
|---|---|
| ESP32 D1 Mini (ESP32-WROOM-32, USB-C, CH9102) | Arduino-Board: „ESP32 Dev Module“ oder „WEMOS D1 MINI ESP32“ |
| Sensirion SEN66 | der eigentliche Sensor |
| Adafruit SEN6x Breakout (#6331) | Adapter, Sensor und Kabel **nicht** enthalten |
| JST-GH-Kabel, 6-polig, 1,25 mm | Sensor → Breakout |
| STEMMA-QT/Qwiic-auf-Dupont-Kabel | Breakout → ESP32 (oder Stiftleiste anlöten) |
| SSD1306 OLED 128×64, I²C (0x3C) | |
| 3 LEDs grün/gelb/rot + je 220 Ω | optional |

## Verdrahtung

| Signal | ESP32 D1 Mini |
|---|---|
| Breakout VIN, OLED VCC | **3.3V** (nicht VCC/5 V, sonst liegt I²C auf 5 V) |
| GND | GND |
| SDA (Breakout + OLED) | IO21 |
| SCL (Breakout + OLED) | IO22 |
| LED grün / gelb / rot | IO25 / IO26 / IO27 |

Pins meiden: SD0–SD3, CLK, CMD (Flash), IO34/35/SVP/SVN (nur Eingang), IO0/2/5/TDI/TDO (Boot-Pins).

## Bibliotheken

- Sensirion I2C SEN66 (Abhängigkeiten mitinstallieren)
- Adafruit SSD1306
- Adafruit GFX Library

## Grenzwerte (im Sketch anpassbar)

| Wert | gut | mittel | lüften |
|---|---|---|---|
| PM2.5 (µg/m³) | < 15 | < 35 | ≥ 35 |
| VOC-Index | < 150 | < 250 | ≥ 250 |
| CO₂ (ppm) | < 1000 | < 1400 | ≥ 1400 |

## Tipps

- Sensor 1–2 m vom Drucker entfernt auf Atemhöhe aufstellen.
- Der VOC-Index lernt die Grundlinie des Raums erst nach einiger Laufzeit; am besten dauerhaft betreiben.
