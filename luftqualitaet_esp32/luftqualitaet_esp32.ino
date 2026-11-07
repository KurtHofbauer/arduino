/*
  ESP32 Luftqualitäts-Anzeige
  ---------------------------
  Hardware:
    - ESP32 DevKit
    - Sensirion SCD41 (echter CO2-Sensor, I2C-Adresse 0x62)
    - SSD1306 OLED 128x64 (I2C-Adresse 0x3C)
    - optional: 3 LEDs (grün/gelb/rot) mit je 220-Ohm-Vorwiderstand

  Verdrahtung (beide I2C-Geräte am selben Bus):
    Sensor/OLED VCC -> 3V3
    Sensor/OLED GND -> GND
    Sensor/OLED SDA -> GPIO 21
    Sensor/OLED SCL -> GPIO 22
    LED grün  -> GPIO 25
    LED gelb  -> GPIO 26
    LED rot   -> GPIO 27

  Bibliotheken (Arduino-IDE > Bibliotheksverwalter):
    - "SparkFun SCD4x Arduino Library"
    - "Adafruit SSD1306"
    - "Adafruit GFX Library"
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "SparkFun_SCD4x_Arduino_Library.h"

// ---------- Pins ----------
#define SDA_PIN     21
#define SCL_PIN     22
#define LED_GREEN   25
#define LED_YELLOW  26
#define LED_RED     27

// ---------- Grenzwerte CO2 (ppm) ----------
const uint16_t CO2_GOOD = 800;   // darunter: gut
const uint16_t CO2_OK   = 1200;  // darunter: mittel, darüber: lüften

// ---------- Display ----------
#define SCREEN_W 128
#define SCREEN_H 64
Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

// ---------- Sensor ----------
SCD4x scd;

// ---------- Verlauf für Mini-Graph ----------
const int HIST = 64;             // 64 Werte * 2 px = 128 px Breite
uint16_t history[HIST];
int histCount = 0;

void showMessage(const char *line1, const char *line2 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 20);
  display.println(line1);
  display.println(line2);
  display.display();
}

void setLeds(uint16_t co2) {
  digitalWrite(LED_GREEN,  co2 <  CO2_GOOD);
  digitalWrite(LED_YELLOW, co2 >= CO2_GOOD && co2 < CO2_OK);
  digitalWrite(LED_RED,    co2 >= CO2_OK);
}

void addToHistory(uint16_t co2) {
  if (histCount < HIST) {
    history[histCount++] = co2;
  } else {
    memmove(history, history + 1, (HIST - 1) * sizeof(uint16_t));
    history[HIST - 1] = co2;
  }
}

void drawGraph() {
  const int top = 46, bottom = 63;
  const int h = bottom - top;
  const uint16_t minV = 400, maxV = 2000;

  for (int i = 0; i < histCount; i++) {
    uint16_t v = constrain(history[i], minV, maxV);
    int barH = map(v, minV, maxV, 1, h);
    display.fillRect(i * 2, bottom - barH, 2, barH, SSD1306_WHITE);
  }
}

void drawScreen(uint16_t co2, float temp, float hum) {
  display.clearDisplay();

  // CO2 groß
  display.setTextSize(3);
  display.setCursor(0, 0);
  display.print(co2);
  display.setTextSize(1);
  display.setCursor(display.getCursorX() + 4, 14);
  display.print("ppm");

  // Bewertung
  display.setCursor(0, 27);
  if (co2 < CO2_GOOD)    display.print("Luft: GUT");
  else if (co2 < CO2_OK) display.print("Luft: MITTEL");
  else                   display.print("Luft: LUEFTEN!");

  // Temperatur & Feuchte
  display.setCursor(0, 37);
  display.print(temp, 1);
  display.print(" C   ");
  display.print(hum, 0);
  display.print(" %rF");

  drawGraph();
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED nicht gefunden – Verdrahtung/Adresse pruefen");
    while (true) delay(100);
  }
  display.setTextColor(SSD1306_WHITE);
  showMessage("Starte Sensor...");

  // startet automatisch die periodische Messung (alle 5 s)
  if (!scd.begin()) {
    Serial.println("SCD41 nicht gefunden");
    showMessage("SCD41 nicht", "gefunden!");
    while (true) delay(100);
  }

  showMessage("Warte auf erste", "Messung (~5 s)...");
}

void loop() {
  if (scd.readMeasurement()) {          // true, sobald neue Werte da sind
    uint16_t co2 = scd.getCO2();
    float temp   = scd.getTemperature();
    float hum    = scd.getHumidity();

    Serial.printf("CO2: %u ppm | %.1f C | %.0f %%rF\n", co2, temp, hum);

    addToHistory(co2);
    setLeds(co2);
    drawScreen(co2, temp, hum);
  }
  delay(500);
}
