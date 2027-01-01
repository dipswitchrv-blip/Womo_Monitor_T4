//#######################################################################
//# Wohnmobil-Monitor 4.0 (Elecrow CrowPanel Advance 5.0 - 800x480 LVGL)
//# ESP32-S3R8 (16MB Flash, 8MB OPI PSRAM, 9MB LittleFS)
//# ESP Core-Version 3.3.12
//# Arduino IDE 1.8.19 -> also runs under 2.3.11
//# JSON GPS on the webpage: 1, 7, 4, 8, 10, 6, 2, 3
//#
//# This Program is designed to get some Values from a Camper, to check and Log.
//# This includes GPS-Coordinates, Temperature, humidity, Air Pressure, 2 Batteries and a Gyroskop to check if the Vehicle is leveled correctly
//#
//# Copyright by Roland Kälin. All rights reserved.
//#
//# This program is free software: you can redistribute it and/or modify
//# it under the terms of the GNU General Public License as published by
//# the Free Software Foundation, either version 3 of the License, or
//# (at your option) any later version.
//#
//# This program is distributed in the hope that it will be useful,
//# but WITHOUT ANY WARRANTY; without even the implied warranty of
//# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
//# GNU General Public License for more details.
//#
//# You should have received a copy of the GNU General Public License
//# along with this program. If not, see <https://gnu.org>.
//#
//# Hardware:
//# - Elecrow CrowPanel Advance 5.0" IPS 800x480 (16-Bit RGB + GT911 Touch)
//# - Gyroskop / Wasserwaage: MPU6050 (I2C GPIO 15/16)
//# - Klima-Sensor: BME680 (I2C GPIO 15/16)
//# - CO2-Sensor: Sensirion SCD40 (I2C GPIO 15/16)
//# - Batterie-ADC: ADS1115 16-Bit I2C ADC (Kanal A0 Aufbau, A1 Starter)
//# - 2 Voltage-Divider 7.5/30K
//# - CO-Sensor: DFRobot Fermion MEMS CO (Analog GPIO 4 / ADC1)
//# - GPS-Modul: Grove Air530 auf Hardware-UART1 (RX GPIO 44, TX GPIO 43)
//# - Piezo-Buzzer via Transistor (GPIO 2)
//#
//# partitions.csv:
//#
//# # Name,   Type, SubType, Offset,  Size, Flags
//# nvs,data,nvs,0x9000,0x5000,
//# otadata,data,ota,0xE000,0x2000,
//# app0,app,ota_0,0x10000,0x380000,
//# app1,app,ota_1,0x390000,0x380000,
//# spiffs,data,spiffs,0x710000,0x8E0000,
//# coredump,data,coredump,0xFF0000,0x10000,
//#
//#######################################################################


// Display-Auswahl: 0 = ST7789 Testdisplay (aktuell), 1 = CrowPanel Advance 5.0" (LVGL)
#define USE_CROWPANEL_LVGL 0
#define DEBUG 3      // Debug-Modus: 0 = Aus, 1 = Serial, 2 = Reserve, 3 = Telnet + Serial
#define OTADEBUG     // Aktiviert drahtloses Debugging über Telnet (Port 23)
uint8_t simBat = 1;  // 1 = Simulationsmodus, 0 = Reale ADS1115-Spannungsmessung

char tmst[30];

#if (DEBUG == 0)
#define D1_Print(...)
#define D1_Println(...)
#define D1_Printf(...)
#define D2_Print(...)
#define D2_Println(...)
#define D2_Printf(...)
#elif (DEBUG == 1)
#define D1_Print(...) Serial.print(__VA_ARGS__)
#define D1_Println(...) Serial.println(__VA_ARGS__)
#define D1_Printf(...) Serial.printf(__VA_ARGS__)
#define D2_Print(...)
#define D2_Println(...)
#define D2_Printf(...)
#elif (DEBUG == 2)
#define D2_Print(...) Serial.print(__VA_ARGS__)
#define D2_Println(...) Serial.println(__VA_ARGS__)
#define D2_Printf(...) Serial.printf(__VA_ARGS__)
#define D1_Print(...)
#define D1_Println(...)
#define D1_Printf(...)
#elif (DEBUG == 3)
#define D1_Print(...) \
  do { \
    debPrint(__VA_ARGS__); \
    if (Serial && Serial.availableForWrite() > 0) Serial.print(__VA_ARGS__); \
  } while (0)
#define D1_Println(...) \
  do { \
    debPrintln(__VA_ARGS__); \
    if (Serial && Serial.availableForWrite() > 0) Serial.println(__VA_ARGS__); \
  } while (0)
#define D1_Printf(...) \
  do { \
    debPrintf(__VA_ARGS__); \
    if (Serial && Serial.availableForWrite() > 0) Serial.printf(__VA_ARGS__); \
  } while (0)
#define D2_Print(...) D1_Print(__VA_ARGS__)
#define D2_Println(...) D1_Println(__VA_ARGS__)
#define D2_Printf(...) D1_Printf(__VA_ARGS__)
#endif

// =========================================================================
// BIBLIOTHEKEN EINBINDEN (OHNE TFT_eSPI / SPI)
// =========================================================================
#include <WebServer.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <TinyGPSPlus.h>
#include <Preferences.h>
#include <Wire.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include "DebugClass.h"
#include <esp_task_wdt.h>
#include "womo_ble.h"
#include <SensirionI2cScd4x.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lvgl.h>
#include <math.h>
#include "src/ui/ui.h"


// =========================================================================
// KONFLIKTFREIE PINS FÜR CROWPANEL ADVANCE 5.0 (ESP32-S3)
// =========================================================================
// Hinweis: GPIOs 3, 7, 9-14, 17-18, 21, 38-42, 45-48 sind für das 16-Bit RGB-Display reserviert!
constexpr uint8_t SDA_PIN      {15};   // I2C SDA (Touch GT911, Backlight 0x30, MPU6050, BME680, SCD40, ADS1115)
constexpr uint8_t SCL_PIN      {16};   // I2C SCL (Touch GT911, Backlight 0x30, MPU6050, BME680, SCD40, ADS1115)
constexpr uint8_t gpsRxPin     {44};   // UART1 RX (Empfang vom GPS-Modul)
constexpr uint8_t gpsTxPin     {43};   // UART1 TX (Senden ans GPS-Modul)
constexpr uint32_t GPSBaud     {9600};
constexpr uint8_t coSensorPin  {4};    // DFRobot Fermion MEMS CO-Sensor (ADC1-Pin, WLAN-sicher)
constexpr uint8_t buzzerPin    {2};    // Aktiver Piezo-Buzzer über Transistor

// =========================================================================
// SYSTEM-STATUS-FLAGS (FÜR SCREEN_NACHRICHTEN & DIAGNOSE)
// =========================================================================
bool i2cBusOk        = false;
bool fsGestartet     = false;
bool mpuVorhanden    = false;
bool bme680Vorhanden = false;
bool scd40Vorhanden  = false;
extern bool adsVorhanden; // wird in Batterien.ino verwaltet

// =========================================================================
// CO UND CO2 SENSOREN
// =========================================================================
SensirionI2cScd4x scd4x;
uint16_t co2Ppm = 0;
int co2Korrektur = -125;              // Korrekturfaktor für SCD40 an frischer Luft (ppm)
float scdTemp = NAN;
float scdHum  = NAN;
unsigned long scdReadDelay = 5000;
unsigned long coReadDelay  = 1000;

extern const uint16_t CO2_MAESSIG_PPM = 1000;
extern const uint16_t CO2_LUEFTEN_PPM = 1200;
extern const uint16_t CO2_ALARM_PPM   = 1500;

extern const float CO_STUFE1_PPM = 30.0f;
extern const float CO_STUFE2_PPM = 50.0f;
extern const float CO_STUFE3_PPM = 100.0f;
extern const float CO_STUFE4_PPM = 300.0f;

uint8_t co2WarnStufe = 0;
uint8_t coWarnStufe  = 0;
bool co2AlarmAktiv = false;
bool coAlarmAktiv  = false;
bool gasAlarmAktiv = false;
bool gasAlarmQuittiert = false;

const unsigned long coAufheizDauerMillis   = 300000UL; // 5 Minuten Aufheiz-/Einmesszeit Fermion CO
const unsigned long coAlarmVerzoegerungMs  = 20000UL;
const float         coRefSpannung          = 3.30f;
const float         coObergrenzeVolt       = 3.00f;    // Vollausschlag Fermion MEMS CO (0..1000 ppm)

unsigned long coStartZeitMillis     = 0;
unsigned long coUeberschreitungStart = 0;
unsigned long coSummeRohwerte       = 0;
int           coAnzahlMessungen     = 0;

bool  coAufheizPhaseAktiv          = true;
bool  coKalibrierungAbgeschlossen  = false;
int   coStatusIndex                = 0;
int   coRestSekunden               = 300;

float coPpm                        = 0.0f;
float coVoltage                    = 0.0f;
float coAktuellerRohwert           = 0.0f;
float coKorrex                     = 50.0f;
float coGrenze                     = 35.0f;

// =========================================================================
// GLOBALE OBJEKTE & VARIABLEN
// =========================================================================
String Version;
const int mainVersion = 4;
const int subVersion  = 0;
uint32_t sketchSizeold = 0;
String sysSetupLogJson = "[]";
bool setupReady = false;
Preferences speicher;

unsigned long timeoutloop = 0;
unsigned long displayTimeout = 60;

const char* ssidAp  = "womo-monitor4";
const char* host_AP = "womo-monitor4";
const byte DNS_PORT = 53;
DNSServer dnsServer;
WebServer server(80);
bool wlanAktiv = false;
bool bleVerbunden = false;
bool bleStatusGeaendert = false;
char blePeerText[24] = "";

String ssids = "";
String passwords = "";
String Heimnetzwerk = "gvp-07932";
String wifiPassold = "00000000";
String adminPassold = "00000000";
bool adminZugriffErlaubt = false;
bool homeNet = false;
uint8_t Neustart = 0;
int resets = 0;
SET_LOOP_TASK_STACK_SIZE(16 * 1024);
bool otaLaeuft = false;
extern bool repeaterAktiv;

#define MAX_SAVED_WIFI 8
struct SavedWifiNet {
  String ssid;
  String pass;
};
SavedWifiNet savedWifis[MAX_SAVED_WIFI];
uint8_t savedWifiCount = 0;




// --- Web-Design & Globales Theme ---
String hintergrundFarbeW;
String buttonFarbeW;
String schriftFarbeW;
int globalTheme = 0;

// --- Batterie-Überwachung & Logging (ADS1115) ---
uint16_t FF = 20;
double batterieAufbau = 0.0;
double batterieAufbauAnzeigewert = 0.0;
double batterieAufbau_alt = -1.0;
double messwertAufbau = 0.0;

double batterieStarter = 0.0;
double batterieStarterAnzeigewert = 0.0;
double batterieStarter_alt = -1.0;
double messwertStarter = 0.0;
double messwertDifferenz = 0.03;

const char* BAT_LIVE_CSV  = "/live_bat.csv";
const char* BAT_TEMP_CSV  = "/live_bat_temp.csv";
const char* BAT_TREND_CSV = "/bat_30d.csv";
const char* BAT_TREND_TMP = "/bat_30d_temp.csv";

unsigned long lastFiveMinWrite = 0;
float ramVoltAufbauSum24h = 0.0;
float ramVoltStarterSum24h = 0.0;
int ramBatCount24h = 0;
float ramVoltAufbauSum14d = 0.0;
float ramVoltStarterSum14d = 0.0;
int ramBatCount14d = 0;

// --- Klima-Sensor (BME680) & Logging ---
float temp = NAN;
float hum  = NAN;
extern float pressureHpa; // wird in Sensoren.ino definiert
unsigned long lastDHTRead = 0;
const unsigned long DHT_INTERVAL = 2500;
unsigned long lastDHTWebAccess = 0;
const unsigned long DHT_WEB_TIMEOUT = 2500;
const char* LIVE_CSV_PATH = "/live_2h.csv";
const char* TEMP_CSV_PATH = "/live_temp.csv";

// --- GPS, Navigation & Systemzeit ---
TinyGPSPlus gps;
double HOME_LAT = 47.300216;
double HOME_LON = 7.175342;
int16_t muM = 0;
int8_t fSpeed = 0;
int8_t sat = 0;
float longi = 0.0;
float lati = 0.0;
uint16_t distHome = 0;
float courseToHome = 0.0;
double courseDrive = 0.0;
String heading = "";
String courseHome = "";
int drehKompass = 0;
int drehKompasshome = 0;

int tagR = 1, monatR = 1, jahrR = 1970;
int stdR = 0, minR = 0, secR = 0;
int zeitZone = 1;
char dataDate[20];
char dataTime[20];

// --- Digitale Wasserwaage (MPU6050) ---
uint8_t mpuAddr = 0x68; // Standard-Adresse MPU6050 (wird im setup automatisch auf 0x69 geprüft)
unsigned long lastMPUWebAccess = 0;
const unsigned long WEB_TIMEOUT = 5000;
uint8_t wasserWaageSave = 0;
float x = 0.0, y = 0.0;
float x_alt = -1.0, y_alt = -1.0;
float x_corr = 0.0, y_corr = 0.0;
float x_filter = 0.0, y_filter = 0.0;
float rollDeg = 0.0, pitchDeg = 0.0;
const float KORREX = 0.05;
int16_t cm_Abweichung_VH = 0;
int16_t cm_Abweichung_LR = 0;
int16_t radLR = 0;
int16_t radVH = 0;
String keilenWo = "";

unsigned long lastLogWrite = 0;
const unsigned long LOG_INTERVAL_Klima_Bat = 60000;

bool buzzerAktiv = true;

#define WDT_TIMEOUT_SEKUNDEN 20

// =========================================================================
// AKTIVER PIEZO-BUZZER (GPIO 2 ÜBER TRANSISTOR, OHNE DELAY)
// =========================================================================
extern volatile uint8_t luftAlarmStufe;
//void updateAirQualityAlarms();
//void readMemory();
//void writeMemory();

void updateBuzzer() {
  if (!buzzerAktiv) {
    digitalWrite(buzzerPin, LOW);
    return;
  }
  static unsigned long lastBuzzerMs = 0;
  static bool buzzerPhase = false;

  // 1. Vollalarm (CO oder CO2, noch nicht quittiert): 500 ms Takt
  if (gasAlarmAktiv && !gasAlarmQuittiert) {
    if (millis() - lastBuzzerMs >= 500UL) {
      lastBuzzerMs = millis();
      buzzerPhase = !buzzerPhase;
      digitalWrite(buzzerPin, buzzerPhase ? HIGH : LOW);
    }
    return;
  }

  // 2. Leichter akustischer Voralarm (CO2 >= 1700 ppm nach 10 Min.): kurzer Piep alle 15s
  if (luftAlarmStufe == 2 && !gasAlarmQuittiert) {
    unsigned long zyklusPos = millis() % 15000UL;
    digitalWrite(buzzerPin, (zyklusPos < 120UL) ? HIGH : LOW);
    return;
  }


  buzzerPhase = false;
  digitalWrite(buzzerPin, LOW);
}




// Core 1 abtrennen
SemaphoreHandle_t i2cMutex = NULL;
TaskHandle_t bgTaskHandle  = NULL;

void backgroundTask(void *pvParameters) {
  esp_task_wdt_add(NULL); // Core-0-Task beim Hardware-Watchdog anmelden

  static unsigned long lastBatLoop   = 0;
  static unsigned long lastCoRead    = 0;
  static unsigned long lastGpsPoll   = 0;
  static unsigned long lastI2CAction = 0;
  static unsigned long lastMPURead   = 0;
  static unsigned long lastSCD40Read = 0;

  for (;;) {
    esp_task_wdt_reset();

    // 1. WLAN, OTA & Webserver
    if (wlanAktiv) {
      ArduinoOTA.handle();
      updateWiFiRoaming();
      if (otaLaeuft) {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }
      if (!repeaterAktiv) {
        dnsServer.processNextRequest();
      }
      server.handleClient();
#ifdef OTADEBUG
      Debug.handle();
      snprintf(tmst, sizeof(tmst), "%04i.%02i.%02i %02i:%02i:%02i_", jahrR, monatR, tagR, stdR, minR, secR);
#endif
    }

    // 2. Batterien (I2C ADS1115) & CO-Sensor
    if (millis() - lastBatLoop > 250) {
      lastBatLoop = millis();
      if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        readBatterie();
        xSemaphoreGive(i2cMutex);
      }
    }
    if (millis() - lastCoRead >= coReadDelay) {
      lastCoRead = millis();
      readCOSensor();
    }

    // 3. Alarme & Buzzer
    updateAirQualityAlarms();
    updateBuzzer();

    // 4. GPS & BLE
    if (millis() - lastGpsPoll >= 20) {
      lastGpsPoll = millis();
      updateGPS();
    }
    loopWomoBLE();

    // 5. Minütliches CSV-Logging
    if (millis() - lastLogWrite > LOG_INTERVAL_Klima_Bat) {
      lastLogWrite = millis();
      if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        readWetter();
        xSemaphoreGive(i2cMutex);
      }
      updateKlimaLog();
      updateBatterieLog();
    }

    // 6. Koordinierte I2C-Sensoren (BME680, SCD40, MPU6050)
    if ((millis() - lastDHTRead > DHT_INTERVAL) && (millis() - lastI2CAction >= 15)) {
      if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        lastI2CAction = millis();
        readWetter();
        xSemaphoreGive(i2cMutex);
      }
    }
    if (scd40Vorhanden && (millis() - lastSCD40Read >= scdReadDelay) && (millis() - lastI2CAction >= 15)) {
      if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        lastI2CAction = millis();
        lastSCD40Read = millis();
        readSCD40();
        xSemaphoreGive(i2cMutex);
      }
    }
    if ((millis() - lastMPURead >= 100) && (millis() - lastI2CAction >= 15)) {
      if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        lastI2CAction = millis();
        lastMPURead   = millis();
        getLevel();
        xSemaphoreGive(i2cMutex);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}



// =========================================================================
// SETUP
// =========================================================================
void setup() {
  Neustart = 0;
  Serial.begin(115200);

  // neopixelWrite(38, 0, 0, 0);
  // delay(500);

  // 1. Gemeinsamen I2C-Bus (GPIO 15 / 16) initialisieren
  if (Wire.begin(SDA_PIN, SCL_PIN)) {
    i2cBusOk = true;
    systemMessageW("I2C Bus", "gestartet", "");
  } else {
    i2cBusOk = false;
    systemMessageW("I2C Bus", "Fehler!", "");
  }
  Wire.setClock(100000);
  Wire.setTimeOut(50);

  // 2. MPU6050 (Wasserwaage, 0x68 oder 0x69) initialisieren
  Wire.beginTransmission(0x68);
  if (Wire.endTransmission() != 0) mpuAddr = 0x69;

  Wire.beginTransmission(mpuAddr);
  if (Wire.endTransmission() == 0) {
    mpuVorhanden = true;
    Wire.beginTransmission(mpuAddr); Wire.write(0x6B); Wire.write(0x00); Wire.endTransmission(); // Sleep-Modus beenden
    Wire.beginTransmission(mpuAddr); Wire.write(0x1C); Wire.write(0x08); Wire.endTransmission(); // Beschleunigung +-4g
    systemMessageW("Wasserwaage", "gestartet", "");
  } else {
    mpuVorhanden = false;
    systemMessageW("Wasserwaage", "Fehler!", "");
  }

  // 2b. BME680 (Klima) & ADS1115 (Batterien) & SCD40 (CO2) initialisieren
  initBME680();
  initADS1115();

  scd4x.begin(Wire, SCD40_I2C_ADDR_62);
  scd4x.stopPeriodicMeasurement();
  delay(50);
  if (scd4x.startPeriodicMeasurement() == 0) {
    scd40Vorhanden = true;
    systemMessageW("SCD40 CO2", "gestartet", "");
    D1_Println("--> SCD40 erfolgreich gestartet.");
  } else {
    scd40Vorhanden = false;
    systemMessageW("SCD40 CO2", "Fehler!", "");
  }

  // 3. NVS-Flash-Speicher öffnen und gespeicherte Einstellungen laden
  if (speicher.begin("credentials", false)) {
    D1_Println("--> Preferences gestartet");
    systemMessageW("Speicher", "gestartet", "");
    resets = speicher.getInt("resets") + 1;
    speicher.putInt("resets", resets);
    speicher.putInt("Neustart", Neustart);
    speicher.end();
    readMemory();
    if (ssids == "" || passwords == "") {
      ssids = "gvp-07932";
      passwords = "794832rk";
    }
    writeMemory();
  } else {
    systemMessageW("Speicher", "Fehler!", "");
  }

  // 4. Freie GPIO-Pins konfigurieren (Fermion CO-Sensor & Piezo-Buzzer)
  pinMode(coSensorPin, INPUT);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  coStartZeitMillis = millis();

  // 5. GPS-Schnittstelle auf Hardware-UART1 (GPIO 44 / 43) starten
  Serial1.begin(GPSBaud, SERIAL_8N1, gpsRxPin, gpsTxPin);
  systemMessageW("Hardware Serial", "gestartet", "");

  heading.reserve(16);
  courseHome.reserve(16);
  int n = 0;
  while ((!gps.date.day() || !gps.date.month() || !gps.date.year() || !gps.location.lng() || !gps.location.lat()) && n < 10) {
    readGPS();
    delay(100);
    n++;
  }

  if (gps.date.day() && gps.date.month() && gps.date.year() && gps.location.lng() && gps.location.lat()) {
    systemMessageW("GPS", "Gestartet", "");
  } else {
    systemMessageW("GPS", "Fehler!", "");
  }

  // 6. Systemzeit formatieren, LittleFS mounten & BLE starten
  checkZero();
  setupFS();
  fsGestartet = true;
  WiFi.mode(WIFI_OFF);
  //false, wenn das touchdisplay dranhängt
  wlanAktiv = false;

  // 7. Webserver-Routen registrieren
  setupWebRoutes();

  // 8. Erste Klima-Messung durchführen & CSV prüfen
  readWetter();
  pruefeUndErstelleKlimaFiles();


  // 9. Sketch-Grösse prüfen & automatische Versionsnummer generieren
  if (ESP.getSketchSize() != sketchSizeold) {
    speicher.begin("credentials", false);
    speicher.putLong("sketchSize", ESP.getSketchSize());

    char tempVersion[32];
    snprintf(tempVersion, sizeof(tempVersion), "%1i.%1i.%04i%02i%02i.%02i%02i", mainVersion, subVersion, jahrR, monatR, tagR, stdR, minR);
    Version = String(tempVersion);

    speicher.putString("Version", Version);
    speicher.end();
  }


  //erst hier wlan und ble starten

  Connect();
  // 10. Neues 5-Zoll LVGL-Touchdisplay starten!
  // 10. I2C-Mutex erstellen & Display starten!
  i2cMutex = xSemaphoreCreateMutex();
#if USE_CROWPANEL_LVGL == 1
  setupDisplayLVGL();
#else
  setupTestDisplayST7789();
#endif

  setupWomoBLE("WomoMonitor_S4");


  // 11. Hardware-Watchdog aktivieren (20s)
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = WDT_TIMEOUT_SEKUNDEN * 1000,
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic = true
  };
  esp_task_wdt_deinit();
  esp_task_wdt_init(&wdt_config);
  esp_task_wdt_add(NULL);

  xTaskCreatePinnedToCore(
    backgroundTask,
    "WomoBgTask",
    16384,          // 16 KB Stack (ausreichend für Webserver, LittleFS & Sensoren)
    NULL,
    1,              // Priorität 1
    &bgTaskHandle,
    0               // Pinning auf Core 0!
  );

  D1_Println("[System] Womo Monitor 4.0 bereit.");

}

// =========================================================================
// LOOP
// =========================================================================
void loop() {
  esp_task_wdt_reset();

#if USE_CROWPANEL_LVGL == 1
  updateDisplayLVGL();
#else
  updateTestDisplayST7789();
#endif

  delay(5);
}
