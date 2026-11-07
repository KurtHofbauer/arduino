/*
  3D-Drucker-Raum: Luftqualitäts-Monitor
  --------------------------------------
  Hardware:
    - ESP32 D1 Mini
    - Sensirion SEN66 + Adafruit SEN6x Breakout (#6331)
      + JST-GH-6-Pin-Kabel (Sensor -> Breakout)
    - SSD1306 OLED 128x64 (I2C, 0x3C)
    - optional: 3 LEDs (grün/gelb/rot) mit je 220-Ohm-Vorwiderstand

  Verdrahtung (Beschriftung auf der Rückseite des ESP32 D1 Mini):
    Breakout VIN  -> 3.3V   (NICHT an VCC/5V, sonst liegen SDA/SCL auf 5 V!)
    Breakout GND  -> GND
    Breakout SDA  -> IO21
    Breakout SCL  -> IO22
    OLED VCC/GND/SDA/SCL -> 3.3V / GND / IO21 / IO22 (gleicher Bus)
    LED grün -> IO25, LED gelb -> IO26, LED rot -> IO27

  Bibliotheken (Arduino-IDE > Bibliotheksverwalter):
    - "Sensirion I2C SEN66"  (Abhängigkeiten mit "Install all" mitinstallieren)
    - "Adafruit SSD1306"
    - "Adafruit GFX Library"

  Anzeige:
    Zeile 1: Gesamtstatus (schlechtester Einzelwert zählt)
    groß:    PM2.5 in µg/m³ (Feinstaub, Hauptindikator beim Drucken)
    darunter VOC-Index, CO2, Temperatur, Feuchte
    unten:   Verlauf PM2.5 der letzten ~10 Minuten
*/

#include <Arduino.h>
#include <Wire.h>
#include <SensirionI2cSen66.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#ifdef NO_ERROR
#undef NO_ERROR
#endif
#define NO_ERROR 0

// ---------- Pins ----------
#define SDA_PIN     21
#define SCL_PIN     22
#define LED_GREEN   25
#define LED_YELLOW  26
#define LED_RED     27

// ---------- Grenzwerte ----------
// PM2.5 in µg/m³ (WHO-Tagesrichtwert 15)
const float PM_GOOD  = 15.0;
const float PM_OK    = 35.0;
// VOC-Index (Sensirion: 100 = normaler Durchschnitt des Raums)
const float VOC_GOOD = 150.0;
const float VOC_OK   = 250.0;
// CO2 in ppm
const uint16_t CO2_GOOD = 1000;
const uint16_t CO2_OK   = 1400;

// ---------- Objekte ----------
Adafruit_SSD1306 display(128, 64, &Wire, -1);
SensirionI2cSen66 sensor;
static char errorMessage[64];

// ---------- Verlauf PM2.5 ----------
const int HIST = 64;                       // 64 Werte * 2 px = 128 px
const unsigned long HIST_INTERVAL = 10000; // alle 10 s ein Wert -> ~10,7 min
float history[HIST];
int histCount = 0;
unsigned long lastHist = 0;

// 0 = gut, 1 = mittel, 2 = schlecht
int level(float v, float good, float ok) {
  if (isnan(v)) return 0;
  if (v < good) return 0;
  if (v < ok)   return 1;
  return 2;
}

void setLeds(int lvl) {
  digitalWrite(LED_GREEN,  lvl == 0);
  digitalWrite(LED_YELLOW, lvl == 1);
  digitalWrite(LED_RED,    lvl == 2);
}

void showMessage(const char *l1, const char *l2 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 20);
  display.println(l1);
  display.println(l2);
  display.display();
}

void addToHistory(float pm) {
  if (isnan(pm)) return;
  if (histCount < HIST) {
    history[histCount++] = pm;
  } else {
    memmove(history, history + 1, (HIST - 1) * sizeof(float));
    history[HIST - 1] = pm;
  }
}

void drawGraph() {
  const int top = 47, bottom = 63, h = bottom - top;
  // Skala: mindestens 0..50 µg/m³, wächst mit, wenn es mehr wird
  float maxV = 50.0;
  for (int i = 0; i < histCount; i++) if (history[i] > maxV) maxV = history[i];

  for (int i = 0; i < histCount; i++) {
    int barH = (int)(history[i] / maxV * h);
    if (barH < 1) barH = 1;
    display.fillRect(i * 2, bottom - barH, 2, barH, SSD1306_WHITE);
  }
}

void drawScreen(float pm25, float voc, uint16_t co2, float temp, float hum, int lvl) {
  display.clearDisplay();
  display.setTextSize(1);

  // Status
  display.setCursor(0, 0);
  if (lvl == 0)      display.print("Luft: GUT");
  else if (lvl == 1) display.print("Luft: MITTEL");
  else               display.print("Luft: LUEFTEN!");

  // PM2.5 groß
  display.setCursor(0, 11);
  display.print("PM2.5");
  display.setTextSize(2);
  display.setCursor(36, 9);
  if (isnan(pm25)) display.print("--");
  else             display.print(pm25, 1);
  display.setTextSize(1);
  display.setCursor(display.getCursorX() + 3, 15);
  display.print("ug");

  // VOC + CO2
  display.setCursor(0, 27);
  display.print("VOC ");
  if (isnan(voc)) display.print("--");
  else            display.print((int)voc);
  display.setCursor(64, 27);
  display.print("CO2 ");
  if (co2 == 0 || co2 == 0xFFFF) display.print("--");
  else                           display.print(co2);

  // Temperatur + Feuchte
  display.setCursor(0, 37);
  if (!isnan(temp)) { display.print(temp, 1); display.print(" C"); }
  display.setCursor(64, 37);
  if (!isnan(hum))  { display.print(hum, 0);  display.print(" %rF"); }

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
    Serial.println("OLED nicht gefunden");
    while (true) delay(100);
  }
  display.setTextColor(SSD1306_WHITE);
  showMessage("Starte SEN66...");

  sensor.begin(Wire, SEN66_I2C_ADDR_6B);

  int16_t error = sensor.deviceReset();
  if (error != NO_ERROR) {
    errorToString(error, errorMessage, sizeof errorMessage);
    Serial.print("deviceReset fehlgeschlagen: ");
    Serial.println(errorMessage);
    showMessage("SEN66 nicht", "gefunden!");
    while (true) delay(100);
  }
  delay(1200);

  error = sensor.startContinuousMeasurement();
  if (error != NO_ERROR) {
    errorToString(error, errorMessage, sizeof errorMessage);
    Serial.print("Messstart fehlgeschlagen: ");
    Serial.println(errorMessage);
    showMessage("Messstart", "fehlgeschlagen!");
    while (true) delay(100);
  }

  showMessage("Sensor waermt auf...", "(VOC/CO2 brauchen etwas)");
}

void loop() {
  delay(1000);

  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN;
  float hum = NAN, temp = NAN, voc = NAN, nox = NAN;
  uint16_t co2 = 0;

  int16_t error = sensor.readMeasuredValues(pm1, pm25, pm4, pm10,
                                            hum, temp, voc, nox, co2);
  if (error != NO_ERROR) {
    errorToString(error, errorMessage, sizeof errorMessage);
    Serial.print("Lesefehler: ");
    Serial.println(errorMessage);
    return;
  }

  bool co2Valid = (co2 != 0 && co2 != 0xFFFF);
  int lvl = max(level(pm25, PM_GOOD, PM_OK),
                level(voc, VOC_GOOD, VOC_OK));
  if (co2Valid) lvl = max(lvl, level((float)co2, CO2_GOOD, CO2_OK));

  if (millis() - lastHist >= HIST_INTERVAL || histCount == 0) {
    addToHistory(pm25);
    lastHist = millis();
  }

  setLeds(lvl);
  drawScreen(pm25, voc, co2, temp, hum, lvl);

  // Serielle Ausgabe (auch gut für den Serial Plotter)
  Serial.printf("PM1:%.1f PM2.5:%.1f PM4:%.1f PM10:%.1f VOC:%.0f NOx:%.0f CO2:%u T:%.1f RH:%.0f\n",
                pm1, pm25, pm4, pm10, voc, nox, co2, temp, hum);
}
