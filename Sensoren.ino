// =========================================================================
// KLIMA-SENSOR (BME680), TAUPUNKT, CO2 (SCD40), CO (MQ-7) & LIVE-LOGGING
// =========================================================================
#include <Adafruit_BME680.h>
#include <math.h>

Adafruit_BME680 bme(&Wire);
float pressureHpa = NAN; // Luftdruck in hPa (für ScreenKLIMA & Webserver)
float vocKohm = NAN;
int iaqIndex = -1;

// Initialisiert den BME680 über I2C (prüft automatisch Adresse 0x76 und 0x77)
void initBME680() {
  if (bme.begin(0x76) || bme.begin(0x77)) {
    bme.setTemperatureOversampling(BME680_OS_8X);
    bme.setHumidityOversampling(BME680_OS_2X);
    bme.setPressureOversampling(BME680_OS_4X);
    bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bme.setGasHeater(0, 0); // Internen Gas-Heizer aus lassen (verfälscht sonst die Temperatur im Gehäuse!)
    bme680Vorhanden = true;
    D1_Println("--> BME680 erfolgreich gestartet.");
  } else {
    bme680Vorhanden = false;
    D1_Println("--> FEHLER: BME680 nicht gefunden (0x76/0x77)!");
  }
}

float berechneTaupunkt(float t, float h) {
  if (h <= 0.0) return 0.0;
  const float a = 17.625;
  const float b = 243.04;
  float alpha = ((a * t) / (b + t)) + log(h / 100.0);
  return (b * alpha) / (a - alpha);
}

// Liest Temperatur (°C), Luftfeuchte (%) und Luftdruck (hPa) vom BME680 aus
void readWetter() {
  lastDHTRead = millis();
  if (!bme680Vorhanden) return;

  if (bme.performReading()) {
    temp  = bme.temperature;
    hum   = bme.humidity;
    vocKohm = bme.gas_resistance / 1000.0f;
    float clampedGas = constrain(vocKohm, 5.0f, 150.0f);
    iaqIndex = (int)roundf(map((long)(clampedGas * 10), 50, 1500, 350, 25));
    pressureHpa = bme.pressure / 100.0f; // Pascal in hPa umrechnen
  } else {
    D1_Println("[BME680] Lesefehler auf I2C-Bus.");
  }
  updateWetterPrognose();
}

// --- MINÜTLICHES DATEN-LOGGING IN ROLLIERENDE CSV-DATEI (bleibt 1:1 erhalten) ---
void updateKlimaLog() {
  if (jahrR <= 1970 || tagR == 0) return;
  if (isnan(temp) || isnan(hum) || (temp == 0.0 && hum == 0.0)) return;

  pruefeUndErstelleKlimaFiles();
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  static const char* wochentage[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
  int y = (monatR < 3) ? (jahrR - 1) : jahrR;
  int wtIndex = (y + y / 4 - y / 100 + y / 400 + t[monatR - 1] + tagR) % 7;

  char timeBuf[64];
  snprintf(timeBuf, sizeof(timeBuf), "%s, %02i.%02i.%02i - %02i:%02i",
           wochentage[wtIndex], tagR, monatR, (jahrR % 100), stdR, minR);

  float dp = berechneTaupunkt(temp, hum);
  String neueZeile = String(timeBuf) + ";" + String(temp, 1) + ";" + String(hum, 1) + ";" + String(dp, 1);

  appendToRollingCsv(LIVE_CSV_PATH, TEMP_CSV_PATH, neueZeile, 120);
}

void pruefeUndErstelleKlimaFiles() {
  if (!LittleFS.exists(LIVE_CSV_PATH)) {
    File file = LittleFS.open(LIVE_CSV_PATH, "w");
    if (file) file.close();
  }
}

void handleGetLiveKlima() {
  lastDHTWebAccess = millis();
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");
  bool firstEntry = true;

  if (LittleFS.exists(LIVE_CSV_PATH)) {
    File file = LittleFS.open(LIVE_CSV_PATH, "r");
    if (file) {
      char lineBuf[256];
      int gesendeteZeilen = 0;
      while (file.available() && gesendeteZeilen < 120) {
        int len = file.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
        lineBuf[len] = '\0';
        String line = String(lineBuf);
        line.trim();
        line.replace("\r", "");
        if (line.length() < 15) continue;

        int s1 = line.indexOf(';');
        int s2 = line.indexOf(';', s1 + 1);
        int s3 = line.indexOf(';', s2 + 1);

        if (s1 != -1 && s2 != -1 && s3 != -1) {
          String zeit = line.substring(0, s1);
          String tVal = line.substring(s1 + 1, s2);
          String hVal = line.substring(s2 + 1, s3);
          String dVal = line.substring(s3 + 1);
          zeit.trim(); tVal.trim(); hVal.trim(); dVal.trim();

          if (tVal.equalsIgnoreCase("nan") || tVal.length() == 0 ||
              hVal.equalsIgnoreCase("nan") || hVal.length() == 0 ||
              dVal.equalsIgnoreCase("nan") || dVal.length() == 0) continue;

          if (!firstEntry) server.sendContent(",");
          String jsonPoint = "{\"time\":\"" + zeit + "\",\"t\":" + tVal + ",\"h\":" + hVal + ",\"d\":" + dVal + "}";
          server.sendContent(jsonPoint);
          firstEntry = false;
          gesendeteZeilen++;
        }
      }
      file.close();
    }
  }
  server.sendContent("]");
  server.sendContent("");
}

void ermittleKlimaSkalierung(int &minOut, int &maxOut) {
  float absolutesMin = 999.0;
  float absolutesMax = -999.0;
  bool datenGefunden = false;

  if (LittleFS.exists(LIVE_CSV_PATH)) {
    File f = LittleFS.open(LIVE_CSV_PATH, "r");
    if (f) {
      while (f.available()) {
        String zeile = f.readStringUntil('\n');
        zeile.trim();
        if (zeile.length() < 15) continue;
        int s1 = zeile.indexOf(';');
        int s2 = zeile.indexOf(';', s1 + 1);
        int s3 = zeile.indexOf(';', s2 + 1);
        if (s1 > 0 && s2 > s1 && s3 > s2) {
          float t  = zeile.substring(s1 + 1, s2).toFloat();
          float h  = zeile.substring(s2 + 1, s3).toFloat();
          float dp = zeile.substring(s3 + 1).toFloat();
          if (t > -40.0 && t < 80.0 && t != 0.0 && h > 0.0 && h <= 100.0) {
            if (t < absolutesMin)  absolutesMin = t;
            if (t > absolutesMax)  absolutesMax = t;
            if (dp < absolutesMin) absolutesMin = dp;
            if (dp > absolutesMax) absolutesMax = dp;
            datenGefunden = true;
          }
        }
      }
      f.close();
    }
  }

  if (datenGefunden && absolutesMin != 999.0 && absolutesMax != -999.0) {
    minOut = (int)floor(absolutesMin - 1.5);
    maxOut = (int)ceil(absolutesMax + 1.5);
    if (minOut == maxOut) {
      minOut -= 2;
      maxOut += 2;
    }
  } else {
    minOut = 15; maxOut = 30;
  }
}

void handleKlimaPage() {
  sendHtmlFile("/klima.html");
}

void handleKlimaHistoryPage() {
  if (!LittleFS.exists("/klimaHistory.html")) {
    server.send(404, "text/plain", "Datei /klimaHistory.html nicht im LittleFS gefunden!");
    return;
  }
  int dynamischesMin = 15, dynamischesMax = 30;
  ermittleKlimaSkalierung(dynamischesMin, dynamischesMax);
  File f = LittleFS.open("/klimaHistory.html", "r");
  String htmlInhalt = f.readString();
  f.close();
  htmlInhalt.replace("%DYN_MIN%", String(dynamischesMin));
  htmlInhalt.replace("%DYN_MAX%", String(dynamischesMax));
  server.send(200, "text/html", htmlInhalt);
}

// --- SCD40 CO2-SENSOR & MQ-7 CO-SENSOR (bleiben 1:1 erhalten) ---
extern int co2Korrektur;

void readSCD40() {
  if (!scd40Vorhanden) return;
  bool dataReady = false;
  uint16_t err = scd4x.getDataReadyStatus(dataReady);
  if (err != 0 || !dataReady) return;

  uint16_t rawCo2 = 0;
  float rawTemp = 0.0f, rawHum = 0.0f;
  err = scd4x.readMeasurement(rawCo2, rawTemp, rawHum);
  if (err == 0 && rawCo2 > 0) {
    int korrigiert = (int)rawCo2 + co2Korrektur;
    co2Ppm  = (korrigiert > 0) ? (uint16_t)korrigiert : 0;
    scdTemp = rawTemp;
    scdHum  = rawHum;
  }
}

void readCOSensor() {
  unsigned long aktuelleMillis = millis();
  uint32_t mv = analogReadMilliVolts(coSensorPin);
  coVoltage = mv / 1000.0f;
  coAktuellerRohwert = (coVoltage / coObergrenzeVolt) * 1000.0f;

  long verbleibendeZeitMs = (long)coAufheizDauerMillis - (long)(aktuelleMillis - coStartZeitMillis);
  coRestSekunden = (verbleibendeZeitMs > 0) ? (int)(verbleibendeZeitMs / 1000L) : 0;

  if (coAufheizPhaseAktiv) {
    if (verbleibendeZeitMs <= 0) {
      coAufheizPhaseAktiv = false;
    } else if (verbleibendeZeitMs <= 30000L) {
      coSummeRohwerte += (unsigned long)coAktuellerRohwert;
      coAnzahlMessungen++;
    }
  }

  if (!coAufheizPhaseAktiv && !coKalibrierungAbgeschlossen) {
    if (coAnzahlMessungen > 0) {
      float berechneterSchnitt = (float)coSummeRohwerte / (float)coAnzahlMessungen;
      if (berechneterSchnitt < 150.0f) coKorrex = berechneterSchnitt;
    }
    coKalibrierungAbgeschlossen = true;
  }

  if (coKalibrierungAbgeschlossen) {
    coPpm = coAktuellerRohwert - coKorrex;
    if (coPpm < 0.0f) coPpm = 0.0f;
  } else {
    coPpm = 0.0f;
  }

  static unsigned long start30Ppm = 0, start50Ppm = 0, start100Ppm = 0, start300Ppm = 0;
  if (!coAufheizPhaseAktiv && coKalibrierungAbgeschlossen) {
    if (coPpm >= 30.0f)  {
      if (start30Ppm == 0) start30Ppm = aktuelleMillis;
      if (aktuelleMillis - start30Ppm >= 7200000UL) coAlarmAktiv = true;
    } else start30Ppm = 0;
    if (coPpm >= 50.0f)  {
      if (start50Ppm == 0) start50Ppm = aktuelleMillis;
      if (aktuelleMillis - start50Ppm >= 3600000UL) coAlarmAktiv = true;
    } else start50Ppm = 0;
    if (coPpm >= 100.0f) {
      if (start100Ppm == 0) start100Ppm = aktuelleMillis;
      if (aktuelleMillis - start100Ppm >= 600000UL) coAlarmAktiv = true;
    } else start100Ppm = 0;
    if (coPpm >= 300.0f) {
      if (start300Ppm == 0) start300Ppm = aktuelleMillis;
      if (aktuelleMillis - start300Ppm >= 30000UL) coAlarmAktiv = true;
    } else start300Ppm = 0;

    if (coAlarmAktiv || coPpm >= 300.0f)       {
      coWarnStufe = 4;
      coStatusIndex = 1;
      coUeberschreitungStart = aktuelleMillis;
    }
    else if (coPpm >= 100.0f)                  {
      coWarnStufe = 3;
      coUeberschreitungStart = start100Ppm;
    }
    else if (coPpm >= 50.0f)                   {
      coWarnStufe = 2;
      coUeberschreitungStart = start50Ppm;
    }
    else if (coPpm >= 30.0f)                   {
      coWarnStufe = 1;
      coUeberschreitungStart = start30Ppm;
    }
    else                                       {
      coWarnStufe = 0;
      coUeberschreitungStart = 0;
    }
  }
}

// =========================================================================
// BAROMETRISCHE WETTERPROGNOSE (QNH + 3H-TENDENZ NACH ZAMBRETTI)
// =========================================================================
extern int16_t muM; // GPS-Höhe über Meer aus Hauptdatei

float pressureSeaLevelHpa = NAN; // Auf Meereshöhe korrigierter Luftdruck (QNH)
float pressureTrend3h     = 0.0f; // Änderung in hPa über die letzten 3 Stunden
int   wetterCode          = 1;    // 0=Sonne, 1=Leicht bewölkt, 2=Bewölkt, 3=Regen, 4=Sturm
String wetterText         = "BERECHNE...";

static float pHistory[12] = {0};  // 12 Werte im 15-Minuten-Takt = 3 Stunden
static uint8_t pHistCount = 0;
static unsigned long lastHistSampleMs = 0;

void updateWetterPrognose() {
  if (!bme680Vorhanden || isnan(pressureHpa) || pressureHpa < 300.0f) return;

  // 1. Auf Meereshöhe (QNH) umrechnen (falls GPS-Höhe plausibel ist)
  float hoehe = (muM > -100 && muM < 5000) ? (float)muM : 0.0f;
  pressureSeaLevelHpa = pressureHpa / powf(1.0f - (hoehe / 44330.0f), 5.255f);

  // 2. Alle 15 Minuten (900.000 ms) einen Referenzwert im Ringpuffer ablegen
  if (pHistCount == 0 || (millis() - lastHistSampleMs >= 900000UL)) {
    lastHistSampleMs = millis();
    if (pHistCount < 12) {
      pHistory[pHistCount++] = pressureSeaLevelHpa;
    } else {
      for (int i = 0; i < 11; i++) pHistory[i] = pHistory[i + 1];
      pHistory[11] = pressureSeaLevelHpa;
    }
  }

  // 3. Tendenz über den ältesten verfügbaren Pufferwert (bis zu 3h) berechnen
  pressureTrend3h = pressureSeaLevelHpa - pHistory[0];

  // 4. Prognose-Stufe ermitteln (Kombination aus Tendenz & QNH-Niveau)
  if (pressureTrend3h <= -3.5f) {
    wetterCode = 4; // Sturm / rascher Wettersturz
    wetterText = "STURM / TIEF";
  } else if (pressureTrend3h <= -1.6f || (pressureSeaLevelHpa < 1005.0f && pressureTrend3h < 0.5f)) {
    wetterCode = 3; // Regen wahrscheinlich
    wetterText = "REGEN";
  } else if (pressureTrend3h >= 1.6f) {
    wetterCode = (pressureSeaLevelHpa >= 1018.0f) ? 0 : 1; // Wetterbesserung / Hochdruck
    wetterText = (wetterCode == 0) ? "SONNIG" : "AUFHEITERND";
  } else {
    // Stabiler Druck: Absolutniveau entscheidet
    if (pressureSeaLevelHpa >= 1022.0f) {
      wetterCode = 0;
      wetterText = "SONNIG";
    } else if (pressureSeaLevelHpa >= 1012.0f) {
      wetterCode = 1;
      wetterText = "HEITER";
    } else {
      wetterCode = 2;
      wetterText = "BEWOELKT";
    }
  }
}
