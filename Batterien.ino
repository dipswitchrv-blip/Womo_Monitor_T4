// =========================================================================
// BATTERIE-MESSUNG ÜBER ADS1115 (16-BIT I2C ADC), SIMULATION & LIVE-API
// =========================================================================
#include <Adafruit_ADS1X15.h>

Adafruit_ADS1115 ads;
bool adsVorhanden = false;

// Spannungsteiler-Faktor für 7.5 kOhm / 30 kOhm: (30 + 7.5) / 7.5 = 5.0
// (Falls du leichte Abweichungen mit dem Multimeter misst, kannst du hier z. B. 5.02f feinjustieren)
const float SPANNUNGSTEILER_FAKTOR = 5.00f;

void initADS1115() {
  if (ads.begin(0x48, &Wire)) {
    // GAIN_ONE = +-4.096 V Messbereich (perfekt für max. 15 V / 5 = 3.0 V am ADS-Eingang!)
    ads.setGain(GAIN_ONE);
    adsVorhanden = true;
    D1_Println("--> ADS1115 (0x48) erfolgreich gestartet.");
  } else {
    adsVorhanden = false;
    D1_Println("--> FEHLER: ADS1115 (0x48) nicht gefunden!");
  }
}

void batterien() {
  server.on("/batterien", []() {
    server.send(200, "application/json", readBatterie());
  });
}

// Misst einen Kanal (0 = Aufbau, 1 = Starter) über den ADS1115 in exakte Volt
float berechneSpannungADS(uint8_t kanal) {
  if (!adsVorhanden) return 0.0f;
  int16_t adc = ads.readADC_SingleEnded(kanal);
  if (adc < 0) adc = 0;
  float pinVolt = ads.computeVolts(adc);
  return pinVolt * SPANNUNGSTEILER_FAKTOR;
}

// --- SIMULATIONS-HILFSFUNKTIONEN (bleiben 1:1 erhalten) ---
static float simAufbauWert = 13.80f;
static float simStarterWert = 12.30f;
static bool simInitialisiert = false;

void ladeLetzteSimWerte() {
  if (simInitialisiert) return;
  simInitialisiert = true;
  if (!LittleFS.exists(BAT_LIVE_CSV)) return;
  File file = LittleFS.open(BAT_LIVE_CSV, "r");
  if (!file) return;

  String letzteGueltigeZeile = "";
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() >= 15) letzteGueltigeZeile = line;
  }
  file.close();

  int s1 = letzteGueltigeZeile.indexOf(';');
  int s2 = letzteGueltigeZeile.indexOf(';', s1 + 1);
  if (s1 != -1 && s2 != -1) {
    float v1 = letzteGueltigeZeile.substring(s1 + 1, s2).toFloat();
    float v2 = letzteGueltigeZeile.substring(s2 + 1).toFloat();
    if (v1 >= 12.0f && v1 <= 15.0f) simAufbauWert = v1;
    if (v2 >= 10.5f && v2 <= 14.0f) simStarterWert = v2;
    float diff = simAufbauWert - simStarterWert;
    if (diff < 1.0f || diff > 2.0f) {
      simStarterWert = constrain(simAufbauWert - 1.50f, 10.80f, 13.50f);
    }
  }
}

void aktualisiereSimWerte() {
  ladeLetzteSimWerte();
  float schrittAufbau = ((rand() % 1001) - 500) / 30000.0f;
  simAufbauWert = constrain(simAufbauWert + schrittAufbau, 12.50f, 14.80f);

  float schrittStarter = ((rand() % 1001) - 500) / 30000.0f;
  simStarterWert = constrain(simStarterWert + schrittStarter, simAufbauWert - 2.00f, simAufbauWert - 1.00f);

  batterieAufbau = roundf(simAufbauWert * 100.0f) / 100.0f;
  float prozentAufbau = constrain(mapfloat(batterieAufbau, 10.0, 15.0, 0.0, 100.0), 0.0, 100.0);
  batterieAufbauAnzeigewert = roundf(prozentAufbau * 10.0f) / 10.0f;

  batterieStarter = roundf(simStarterWert * 100.0f) / 100.0f;
  float prozentStarter = constrain(mapfloat(batterieStarter, 10.0, 15.0, 0.0, 100.0), 0.0, 100.0);
  batterieStarterAnzeigewert = roundf(prozentStarter * 10.0f) / 10.0f;
}

// Misst beide Batterien über ADS1115; schaltet simBat dauerhaft auf 0, sobald > 10.0 V real anliegen
String readBatterie() {
  uint32_t jetzt = millis();
  static uint32_t vorhin = 0;

  if (jetzt - vorhin >= 250) { // 250 ms Intervall schont den I2C-Bus für LVGL & MPU6050
    vorhin = jetzt;

    if (simBat == 1 && adsVorhanden) {
      static uint8_t realSpannungZaehler = 0;
      float vAufbauCheck  = berechneSpannungADS(0);
      float vStarterCheck = berechneSpannungADS(1);

      if (vAufbauCheck > 10.0f || vStarterCheck > 10.0f) {
        realSpannungZaehler++;
        if (realSpannungZaehler >= 4) {
          simBat = 0;
          writeMemory();
          D1_Println("--> Reale Batteriespannung (>10V) am ADS1115 erkannt: simBat auf 0 gesetzt!");
          systemMessageW("Batterie-Modus", "Reale Spannung erkannt - Simulation beendet", "");
        }
      } else {
        realSpannungZaehler = 0;
      }
    }

    if (simBat == 1) {
      aktualisiereSimWerte();
    } else if (adsVorhanden) {
      static float filtAufbau = 0.0f;
      static float filtStarter = 0.0f;

      messwertAufbau = berechneSpannungADS(0);
      batterieAufbau = filternWert(messwertAufbau, filtAufbau, FF);

      if (fabs(messwertAufbau - batterieAufbau_alt) >= messwertDifferenz) {
        float prozentAufbau = constrain(mapfloat(batterieAufbau, 10.0, 15.0, 0.0, 100.0), 0.0, 100.0);
        batterieAufbauAnzeigewert = roundf(prozentAufbau * 10.0) / 10.0;
        batterieAufbau_alt = batterieAufbau;
      }

      messwertStarter = berechneSpannungADS(1);
      batterieStarter = filternWert(messwertStarter, filtStarter, FF);

      if (fabs(messwertStarter - batterieStarter_alt) >= messwertDifferenz) {
        float prozentStarter = constrain(mapfloat(batterieStarter, 10.0, 15.0, 0.0, 100.0), 0.0, 100.0);
        batterieStarterAnzeigewert = roundf(prozentStarter * 10.0) / 10.0;
        batterieStarter_alt = batterieStarter;
      }
    }
  }

  const char* achtung = (batterieStarter <= 12.20) ? "Achtung Tiefentladung droht" : "";
  double bAufbau   = isnan(batterieAufbau) ? 0.0 : batterieAufbau;
  double pAufbau   = isnan(batterieAufbauAnzeigewert) ? 0.0 : batterieAufbauAnzeigewert;
  double bStarter  = isnan(batterieStarter) ? 0.0 : batterieStarter;
  double pStarter  = isnan(batterieStarterAnzeigewert) ? 0.0 : batterieStarterAnzeigewert;

  static char buf[160];
  snprintf(buf, sizeof(buf), "[\"OK\",\"%.2f\",\"%.1f\",\"%.2f\",\"%.1f\",\"%s\"]",
           bAufbau, pAufbau, bStarter, pStarter, achtung);
  return String(buf);
}

// --- ROLLING-CSV & WEB-HANDLER (bleiben 1:1 unverändert!) ---
void appendToRollingCsv(const char* csvPath, const char* tmpPath, const String& neueZeile, int maxZeilen) {
  int zeilenAnzahl = 0;
  if (LittleFS.exists(csvPath)) {
    File checkFile = LittleFS.open(csvPath, "r");
    if (checkFile) {
      while (checkFile.available()) {
        String line = checkFile.readStringUntil('\n');
        line.trim();
        if (line.length() > 5) zeilenAnzahl++;
      }
      checkFile.close();
    }
  }

  if (zeilenAnzahl >= maxZeilen) {
    File srcFile = LittleFS.open(csvPath, "r");
    File destFile = LittleFS.open(tmpPath, "w");
    if (srcFile && destFile) {
      char lineBuf[128];
      int index = 0;
      while (srcFile.available()) {
        int len = srcFile.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
        lineBuf[len] = '\0';
        String currentLine = String(lineBuf);
        currentLine.trim();
        if (currentLine.length() < 12) continue;
        index++;
        if (index == 1) continue;
        destFile.println(currentLine);
      }
      destFile.println(neueZeile);
      srcFile.close();
      destFile.close();
      LittleFS.remove(csvPath);
      LittleFS.rename(tmpPath, csvPath);
    }
  } else {
    File file = LittleFS.open(csvPath, zeilenAnzahl > 0 ? "a" : "w");
    if (file) {
      file.println(neueZeile);
      file.close();
    }
  }
}

void updateBatterieLog() {
  if (jahrR == 0 || tagR == 0) return;
  if (batterieAufbau == 0.0 && batterieStarter == 0.0) return;

  ramVoltAufbauSum24h += batterieAufbau;
  ramVoltStarterSum24h += batterieStarter;
  ramBatCount24h++;

  if (millis() - lastFiveMinWrite >= 300000 || lastFiveMinWrite == 0) {
    lastFiveMinWrite = millis();
    float avgLiveAufbau = ramVoltAufbauSum24h / ramBatCount24h;
    float avgLiveStarter = ramVoltStarterSum24h / ramBatCount24h;
    ramVoltAufbauSum24h = 0.0;
    ramVoltStarterSum24h = 0.0;
    ramBatCount24h = 0;

    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    static const char* wochentage[] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
    int y = (monatR < 3) ? (jahrR - 1) : jahrR;
    int wtIndex = (y + y / 4 - y / 100 + y / 400 + t[monatR - 1] + tagR) % 7;

    char timeBuf[32];
    snprintf(timeBuf, sizeof(timeBuf), "%s, %02i.%02i.%02i - %02i:%02i",
             wochentage[wtIndex], tagR, monatR, (jahrR % 100), (stdR % 24), minR);

    String neueZeileLive = String(timeBuf) + ";" + String(avgLiveAufbau, 2) + ";" + String(avgLiveStarter, 2);
    appendToRollingCsv(BAT_LIVE_CSV, BAT_TEMP_CSV, neueZeileLive, 288);

    ramVoltAufbauSum14d += avgLiveAufbau;
    ramVoltStarterSum14d += avgLiveStarter;
    ramBatCount14d++;

    if (ramBatCount14d >= 12) {
      float avgHourAufbau = ramVoltAufbauSum14d / ramBatCount14d;
      float avgHourStarter = ramVoltStarterSum14d / ramBatCount14d;
      ramVoltAufbauSum14d = 0.0;
      ramVoltStarterSum14d = 0.0;
      ramBatCount14d = 0;

      String neueZeileTrend = String(timeBuf) + ";" + String(avgHourAufbau, 2) + ";" + String(avgHourStarter, 2);
      appendToRollingCsv(BAT_TREND_CSV, BAT_TREND_TMP, neueZeileTrend, 336);
    }
  }
}

void streamBatCsvAsJson(const char* csvPath, const char* key1, const char* key2, const char* key3, int minLen) {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");
  bool firstEntry = true;

  if (LittleFS.exists(csvPath)) {
    File file = LittleFS.open(csvPath, "r");
    if (file) {
      char lineBuf[128];
      while (file.available()) {
        int len = file.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
        lineBuf[len] = '\0';
        String line = String(lineBuf);
        line.trim();
        line.replace("\r", "");
        if (line.length() < minLen) continue;

        int firstSemi = line.indexOf(';');
        int secondSemi = line.indexOf(';', firstSemi + 1);
        if (firstSemi != -1 && secondSemi != -1) {
          String zeit = line.substring(0, firstSemi);
          String b1Val = line.substring(firstSemi + 1, secondSemi);
          String b2Val = line.substring(secondSemi + 1);
          zeit.trim(); b1Val.trim(); b2Val.trim();

          if (!firstEntry) server.sendContent(",");
          String jsonPoint = "{\"" + String(key1) + "\":\"" + zeit + "\",\"" + String(key2) + "\":" + b1Val + ",\"" + String(key3) + "\":" + b2Val + "}";
          server.sendContent(jsonPoint);
          firstEntry = false;
        }
      }
      file.close();
    }
  }
  server.sendContent("]");
  server.sendContent("");
}

void handleGetLiveBatterie() {
  streamBatCsvAsJson(BAT_LIVE_CSV, "time", "v", "a", 15);
}
void handleGetBatHistory()   {
  streamBatCsvAsJson(BAT_TREND_CSV, "label", "b1", "b2", 12);
}
void handleGetBatterienPage() {
  sendHtmlFile("/batteriePage.html");
}
