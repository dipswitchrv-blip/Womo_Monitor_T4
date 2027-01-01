extern float pressureHpa;
extern int iaqIndex;
extern bool bme680Vorhanden;
extern volatile uint8_t luftAlarmStufe;

// =========================================================================
// WEBSERVER-ROUTEN & API-ENDPUNKTE
// =========================================================================

void sendHtmlFile(const char* path) {
  if (LittleFS.exists(path)) {
    File file = LittleFS.open(path, "r");
    server.streamFile(file, "text/html");
    file.close();
  } else {
    server.send(404, "text/plain", String(path) + " fehlt im LittleFS!");
  }
}

void setupWebRoutes() {
  // --- STARTSEITE (GET) & WLAN-PASSWORT-WECHSEL (POST) ---
  server.on("/", HTTP_GET, []() {
    adminZugriffErlaubt = false;
    D1_Println("--> Startseite aufgerufen: Admin-Sitzung beendet.");
    sendHtmlFile("/index.html");
  });

  server.on("/", HTTP_POST, []() {
    if (server.hasArg("old_pwd") && server.hasArg("new_pwd")) {
      String newPwd = server.arg("new_pwd");
      if (newPwd.length() < 8) {
        server.send(400, "text/plain", "Passwort muss mindestens 8 Zeichen lang sein!");
        return;
      }
      if (server.arg("old_pwd") == wifiPassold) {
        wifiPassold = newPwd;

        writeMemory();
        adminZugriffErlaubt = false;
        server.send(200, "text/plain", "OK");
        delay(500);
        ESP.restart();
        return;
      }
      server.send(401, "text/plain", "Falsches altes Passwort!");
      return;
    }
    server.send(400, "text/plain", "Fehlerhafte Formulardaten!");
  });

  // --- GLOBALE THEME-API (0 = Digital, 1 = Analog, 2 = Nixie, 3 = Steampunk) ---
  server.on("/api/getTheme", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.send(200, "application/json", "{\"theme\":" + String(globalTheme) + "}");
  });

  server.on("/api/ble-clear-bonds", HTTP_POST, []() {
    String pw = server.hasArg("password") ? server.arg("password") : "";
    if (pw.length() > 0 && pw == adminPassold) {
      NimBLEDevice::deleteAllBonds();
      D1_Println("[Web-API] Alle BLE-Kopplungen geloescht!");
      server.send(200, "application/json", "{\"status\":\"bonds_cleared\"}");
      return;
    }
    server.send(403, "application/json", "{\"error\":\"Passwort falsch\"}");
  });

  server.on("/api/setTheme", HTTP_POST, []() {
    if (server.hasArg("theme")) {
      globalTheme = server.arg("theme").toInt();
      writeMemory();
      server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
      server.send(200, "application/json", "{\"status\":\"ok\",\"theme\":" + String(globalTheme) + "}");
    } else {
      server.send(400, "application/json", "{\"status\":\"error\"}");
    }
  });

  // --- STATISCHE & EINFACHE HTML-SEITEN ---
  // 1. Nur die 3 Systemfarben als winziges CSS liefern (ca. 100 Bytes RAM)
  server.on("/vars.css", HTTP_GET, []() {
    String vars = ":root { --favcolor: " + hintergrundFarbeW + "; "
                  "--favcolors: " + schriftFarbeW + "; "
                  "--buttoncolors: " + buttonFarbeW + "; }";
    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.send(200, "text/css", vars);
  });

  // 2. f.css direkt in kleinen Häppchen aus dem LittleFS streamen (beliebig gross möglich!)
  server.on("/f.css", HTTP_GET, []() {
    File file = LittleFS.open("/f.css", "r");
    if (!file) {
      server.send(404, "text/plain", "f.css nicht gefunden");
      return;
    }
    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.streamFile(file, "text/css");
    file.close();
  });
  server.serveStatic("/chart.umd.min.js", LittleFS, "/chart.umd.min.js");
  server.serveStatic("/levelPage.html", LittleFS, "/levelPage.html");
  server.serveStatic("/wifiHomePage.html", LittleFS, "/wifiHomePage.html");

  server.on("/gpsPage.html", HTTP_GET, []() {
    sendHtmlFile("/gpsPage.html");
  });
  server.on("/gpspage.html", HTTP_GET, []() {
    sendHtmlFile("/gpsPage.html");
  });
  server.on("/wifi", HTTP_GET, []() {
    sendHtmlFile("/wifiPassPage.html");
  });
  server.on("/checkPage.html", HTTP_GET, []() {
    sendHtmlFile("/checkPage.html");
  });
  server.on("/homeCoordPage.html", HTTP_GET, []() {
    sendHtmlFile("/homeCoordPage.html");
  });
  server.on("/resetPage.html", HTTP_GET, []() {
    sendHtmlFile("/resetPage.html");
  });
  server.on("/systemPage.html", HTTP_GET, []() {
    sendHtmlFile("/systemPage.html");
  });

  // --- SYSTEMZEIT, STARTPROTOKOLL & FARBEN ---
  server.on("/getDateTime", HTTP_GET, []() {
    char timeBuffer[100];
    snprintf(timeBuffer, sizeof(timeBuffer), "{\"date\":\"%02i.%02i.%04i\",\"time\":\"%02i:%02i:%02i\",\"version\":\"%s\"}",
             tagR, monatR, jahrR, stdR, minR, secR, Version.c_str());
    server.send(200, "application/json", timeBuffer);
  });

  server.on("/api/get-system-messages", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.send(200, "application/json", sysSetupLogJson);
  });

  server.on("/farbenPage.html", handleFarbenPage);
  server.on("/getLiveColors", handleGetLiveColors);
  // --- WIFI-VERWALTUNG & HEIMKOORDINATEN ---
  server.on("/savewifi", HTTP_POST, handleSaveWifiHome);
  server.on("/api/wifi-list", HTTP_GET, handleGetWifiList);
  server.on("/api/wifi-delete", HTTP_POST, handleDeleteWifi);
  server.on("/getCurrentSSID", HTTP_GET, handleGetCurrentSSID);
  server.on("/scanWifiNetze", HTTP_GET, handleScanWifiNetze);
  server.on("/saveWifiHome", HTTP_POST, handleSaveWifiHome);
  server.on("/api/wifi-connect", HTTP_POST, handleConnectSavedWifi);

  server.on("/api/get-home-coords", HTTP_GET, []() {
    readGPS();
    String json = "{\"HOME_LAT\":" + String(HOME_LAT, 5) + ",\"HOME_LON\":" + String(HOME_LON, 5) + ",\"lati\":" + String(lati, 5) + ",\"longi\":" + String(longi, 5) + "}";
    server.send(200, "application/json", json);
  });

  server.on("/api/save-home-coords", HTTP_POST, []() {
    if (server.hasArg("HOME_LAT")) HOME_LAT = server.arg("HOME_LAT").toDouble();
    if (server.hasArg("HOME_LON")) HOME_LON = server.arg("HOME_LON").toDouble();
    writeMemory();
    D1_Println("--- Heimkoordinaten im Flash gesichert! ---");
    server.send(200, "application/json", "{\"status\":\"success\"}");
  });

  // --- WASSERWAAGE (MPU6050) ---
  server.on("/liveData", HTTP_GET, []() {
    lastMPUWebAccess = millis();
    woKeilen();
    String json = "{\"x\":" + String(x, 2) + ",\"y\":" + String(y, 2) + ",\"vh_cm\":" + String((int32_t)cm_Abweichung_VH) + ",\"lr_cm\":" + String((int32_t)cm_Abweichung_LR) + ",\"hinweis\":\"" + keilenWo + "\"}";
    server.send(200, "application/json", json);
  });

  server.on("/setZero", HTTP_GET, []() {
    kalibriereWasserwaage();
    server.send(200, "application/json", "{\"status\":\"kalibriert\"}");
  });

  // --- KLIMA & BATTERIEN ---
  server.on("/klima.html", HTTP_GET, []() {
    sendHtmlFile("/klima.html");
  });
  server.on("/liveKlima", handleGetLiveKlima);
  server.on("/klimaHistory.html", HTTP_GET, handleKlimaHistoryPage);

  server.on("/liveWohnraum", HTTP_GET, []() {
    lastDHTWebAccess = millis();
    float tOut = isnan(temp) ? 0.0f : temp;
    float hOut = isnan(hum)  ? 0.0f : hum;
    float pOut = (bme680Vorhanden && !isnan(pressureHpa) && pressureHpa > 300.0f) ? pressureHpa : 0.0f;
    int iaqOut = (bme680Vorhanden && iaqIndex >= 0) ? iaqIndex : 0;

    String json = "{";
    json += "\"temp\":" + String(tOut, 1) + ",";
    json += "\"hum\":" + String(hOut, 1) + ",";
    json += "\"pressure\":" + String(pOut, 0) + ",";
    json += "\"iaq\":" + String(iaqOut) + ",";
    json += "\"co2\":" + String(scd40Vorhanden ? co2Ppm : 0) + ",";
    json += "\"co2Stufe\":" + String(co2WarnStufe) + ",";
    json += "\"co\":" + String(coPpm, 1) + ",";
    json += "\"coStufe\":" + String(coWarnStufe) + ",";
    json += "\"coHeizt\":" + String(coAufheizPhaseAktiv ? 1 : 0) + ",";
    json += "\"coRest\":" + String(coRestSekunden) + ",";
    json += "\"gasAlarm\":" + String((luftAlarmStufe == 3 || coAlarmAktiv || co2AlarmAktiv) ? 1 : 0);
    json += "}";

    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.send(200, "application/json", json);
  });

  server.on("/api/bat-history", HTTP_GET, handleGetBatHistory);
  server.on("/liveBatterie", HTTP_GET, handleGetLiveBatterie);
  server.on("/batteriePage.html", HTTP_GET, []() {
    sendHtmlFile("/batteriePage.html");
  });

  // --- SUB-MODULE REGISTRIEREN ---
  gpsWeb();
  batterien();

  // --- GESCHÜTZTER ADMIN- & RESET-BEREICH ---
  setupAdminRoutes();
}

void setupAdminRoutes() {

  server.on("/admin", HTTP_GET, []() {
    if (!adminZugriffErlaubt) {
      sendHtmlFile("/login.html");
      return;
    }
    sendHtmlFile("/adminPage.html");
  });
  server.on("/login.html", HTTP_GET, []() {
    sendHtmlFile("/login.html");
  });

  server.on("/api/login", HTTP_POST, []() {
    if (server.hasArg("password") && server.arg("password") == adminPassold) {
      adminZugriffErlaubt = true;
      D1_Println("Admin Zugriff erlaubt");
      server.send(200, "application/json", "{\"status\":\"success\"}");
      return;
    }
    adminZugriffErlaubt = false;
    D1_Println("Admin Zugriff verweigert");
    server.send(401, "application/json", "{\"status\":\"failed\"}");
  });

  server.on("/logout", HTTP_GET, []() {
    adminZugriffErlaubt = false;
    server.sendHeader("Location", "/admin");
    server.send(302, "text/plain", "Ausgeloggt");
  });

  server.on("/api/values", HTTP_GET, []() {
    if (!adminZugriffErlaubt) {
      server.send(401, "application/json", "{}");
      return;
    }
    String json = "{\"FF\":" + String(FF)
                  + ",\"displayTimeout\":" + String(displayTimeout)
                  + ",\"zeitZone\":" + String(zeitZone)
                  + ",\"radHV\":" + String(radVH)
                  + ",\"radLR\":" + String(radLR)
                  + ",\"messwertDifferenz\":" + String(messwertDifferenz, 2)
                  + ",\"simBat\":" + String(simBat)
                  + ",\"buzzerAktiv\":" + String(buzzerAktiv ? 1 : 0) + "}";
    server.send(200, "application/json", json);
  });

  // In /api/save (Webserver.ino):
  server.on("/api/save", HTTP_POST, []() {
    if (!adminZugriffErlaubt) {
      server.send(401, "application/json", "{}");
      return;
    }
    if (server.hasArg("FF")) FF = server.arg("FF").toInt();
    if (server.hasArg("displayTimeout")) displayTimeout = server.arg("displayTimeout").toInt();
    if (server.hasArg("zeitZone")) zeitZone = server.arg("zeitZone").toInt();
    if (server.hasArg("radHV")) radVH = server.arg("radHV").toInt();
    if (server.hasArg("radLR")) radLR = server.arg("radLR").toInt();
    if (server.hasArg("messwertDifferenz")) messwertDifferenz = server.arg("messwertDifferenz").toFloat();
    if (server.hasArg("simBat")) {
      simBat = server.arg("simBat").toInt();
      simInitialisiert = false;
    }
    if (server.hasArg("buzzerAktiv")) {
      buzzerAktiv = (server.arg("buzzerAktiv").toInt() == 1);
      if (!buzzerAktiv) digitalWrite(buzzerPin, LOW);
    }

    writeMemory();
    server.send(200, "application/json", "{\"status\":\"success\"}");
  });

  server.on("/api/change-password", HTTP_POST, []() {
    if (!adminZugriffErlaubt) {
      server.send(401, "application/json", "{\"error\":\"Nicht angemeldet\"}");
      return;
    }
    String oldPwd = server.hasArg("old_pwd") ? server.arg("old_pwd") : server.arg("oldPassword");
    String newPwd = server.hasArg("new_pwd") ? server.arg("new_pwd") : server.arg("newPassword");

    if (oldPwd != "" && newPwd != "" && oldPwd == adminPassold) {
      adminPassold = newPwd;
      writeMemory();
      adminZugriffErlaubt = false;
      server.send(200, "text/plain", "OK");
      delay(500);
      ESP.restart();
      return;
    }
    server.send(403, "text/plain", "Falsches altes Passwort!");
  });

  server.on("/api/execute-system-reset", HTTP_POST, []() {
    if (server.hasArg("password") && server.arg("password") == adminPassold) {
      D1_Println("--> RESET GEPRÜFT: Setze Reset-Zähler auf 0, sichere Daten & starte neu...");
      resets = 0;
      writeMemory();
      adminZugriffErlaubt = false;
      server.send(200, "text/plain", "OK");
      delay(500);
      ESP.restart();
      return;
    }
    String errorHtml = "<!DOCTYPE html><html lang='de'><head><meta charset='UTF-8'></head><body>"
                       "<script>alert('Admin-Passwort falsch!'); window.location.href = '/resetPage.html';</script>"
                       "</body></html>";
    server.send(200, "text/html", errorHtml);
  });
}
