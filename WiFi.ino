// =========================================================================
// WLAN-VERWALTUNG (ACCESS-POINT-PASSWORT & HEIMNETZWERK-SCAN)
// =========================================================================
extern bool connectToSpecificSavedWifi(const String& targetSsid);
extern bool repeaterAktiv;

// Verarbeitet das Formular zur Änderung des eigenen Wohnmobil-Access-Point-Passworts
void handleSaveWiFi() {
  // Prüfen, ob altes Passwort sowie beide Bestätigungsfelder im POST-Request enthalten sind
  if (server.hasArg("old_pwd") && server.hasArg("new_pwd") && server.hasArg("new_pwd2")) {
    String eingabeAltesPass = server.arg("old_pwd");  // Bisheriges Passwort aus dem Formular
    String neuesPass        = server.arg("new_pwd");  // Gewünschtes neues Passwort (Feld 1)
    String neuesPass2       = server.arg("new_pwd2"); // Wiederholung des neuen Passworts (Feld 2)

    // --- Prüfung 1: Stimmt das eingegebene alte Passwort? ---
    if (eingabeAltesPass != wifiPassold) {
      String errorHtml = "<!DOCTYPE html><html lang='de'><head><meta charset='UTF-8'></head><body>";
      errorHtml += "<script>alert('Das eingegebene alte WiFi-Passwort ist falsch!'); window.location.href = '/wifi';</script>";
      errorHtml += "</body></html>";
      server.send(200, "text/html", errorHtml);     // Fehlermeldung als Browser-Alert senden und zurückleiten
      return;
    }

    // --- Prüfung 2: Stimmen beide neuen Passwörter überein? ---
    if (neuesPass != neuesPass2) {
      String errorHtml = "<!DOCTYPE html><html lang='de'><head><meta charset='UTF-8'></head><body>";
      errorHtml += "<script>alert('Die neuen WiFi-Passwörter stimmen nicht überein!'); window.location.href = '/wifi';</script>";
      errorHtml += "</body></html>";
      server.send(200, "text/html", errorHtml);
      return;
    }

    // --- Prüfung 3: WPA2-Mindestlänge von 8 Zeichen einhalten ---
    if (neuesPass.length() < 8) {
      String errorHtml = "<!DOCTYPE html><html lang='de'><head><meta charset='UTF-8'></head><body>";
      errorHtml += "<script>alert('Das WLAN-Passwort muss mindestens 8 Zeichen lang sein!'); window.location.href = '/wifi';</script>";
      errorHtml += "</body></html>";
      server.send(200, "text/html", errorHtml);
      return;
    }

    // --- Passwort übernehmen, auf OLED anzeigen und im NVS-Flash sichern ---
    wifiPassold = neuesPass;                         // Neues AP-Passwort in globale Variable setzen
    writeMemory();                                   // Dauerhaft im NVS-Flash speichern

    // Bestätigungs-HTML im Design des Wohnmobil-Monitors (nutzt Variablen aus /f.css) aufbauen
    String successHtml = "<!DOCTYPE html><html lang='de'><head>";
    successHtml += "<meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    successHtml += "<link rel='stylesheet' type='text/css' href='/f.css'>";
    successHtml += "<style>body{display:flex!important;flex-direction:column!important;justify-content:center!important;align-items:center!important;height:100vh;margin:0;}</style>";
    successHtml += "</head><body>";
    successHtml += "<div class='form-group' style='background-color: var(--buttoncolors); color: var(--favcolors); padding:25px; border-radius:30px; width:280px; text-align:center; box-shadow:4px 4px #707070;'>";
    successHtml += "<h1 style='font-size:22px; margin:0 0 10px 0;'>Neustart läuft</h1>";
    successHtml += "<p style='font-size:14px; margin:0; line-height:1.4;'>Das WiFi-Passwort wurde geändert. Der Monitor startet jetzt blitzschnell neu...</p>";
    successHtml += "</div>";
    successHtml += "<script>setTimeout(function() { window.location.href = '/'; }, 4000);</script>"; // Nach 4 Sek. zur Startseite
    successHtml += "</body></html>";

    server.send(200, "text/html", successHtml);     // Bestätigungsseite an Browser ausliefern
    delay(50);                                       // Kurz warten, damit das TCP-Paket den ESP32 verlässt

    D1_Println("--> Starte ESP32 nach WiFi-Wechsel SOFORT neu...");
    ESP.restart();                                   // Neustart, damit der Access Point das neue Passwort aktiv nutzt
    return;
  } else {
    server.send(400, "text/plain", "Fehlerhafte Formulardaten empfangen!");
  }
}

// =========================================================================
// WLAN-SCANNER & AKTUELLE CLIENT-SSID ABFRAGEN
// =========================================================================

// Liefert die aktuell gespeicherte Client-WLAN-SSID als JSON-Objekt an die Webseite
void handleGetCurrentSSID() {
  String safeSsid = ssids;                           // Lokale Kopie für JSON-Bereinigung erstellen
  safeSsid.replace("\"", "\\\"");                    // Eventuelle Anführungszeichen im WLAN-Namen maskieren
  String json = "{\"current_ssid\":\"" + safeSsid + "\"}";
  server.send(200, "application/json", json);
}

// Scannt alle erreichbaren WLAN-Netzwerke, sortiert sie nach Signalstärke und filtert Duplikate
void handleScanWifiNetze() {
  String safeCurrent = ssids;
  safeCurrent.replace("\"", "\\\"");
  String json = "{\"current_ssid\":\"" + safeCurrent + "\",\"networks\":[";

  int n = WiFi.scanNetworks();
  if (n > 0) {
    // 1. Index-Array anlegen und absteigend nach Signalstärke (RSSI) sortieren
    int idx[n];
    for (int i = 0; i < n; ++i) idx[i] = i;
    for (int i = 0; i < n - 1; ++i) {
      for (int j = i + 1; j < n; ++j) {
        if (WiFi.RSSI(idx[j]) > WiFi.RSSI(idx[i])) {
          int tmp = idx[i];
          idx[i] = idx[j];
          idx[j] = tmp;
        }
      }
    }

    // 2. Sortiert ausgeben & doppelte SSIDs (z. B. Mesh/Repeater) überspringen (stärkstes bleibt)
    bool firstItem = true;
    for (int k = 0; k < n; ++k) {
      int i = idx[k];
      String netName = WiFi.SSID(i);
      if (netName.length() == 0) continue; // Versteckte Netze ohne Namen ausblenden

      bool duplicate = false;
      for (int prev = 0; prev < k; ++prev) {
        if (WiFi.SSID(idx[prev]) == netName) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) continue;

      String authType;
      switch (WiFi.encryptionType(i)) {
        case WIFI_AUTH_OPEN:            authType = "offen"; break;
        case WIFI_AUTH_WEP:             authType = "WEP"; break;
        case WIFI_AUTH_WPA_PSK:         authType = "WPA"; break;
        case WIFI_AUTH_WPA2_PSK:        authType = "WPA2"; break;
        case WIFI_AUTH_WPA_WPA2_PSK:    authType = "WPA+WPA2"; break;
        case WIFI_AUTH_WPA3_PSK:        authType = "WPA3"; break;
        case WIFI_AUTH_WPA2_WPA3_PSK:   authType = "WPA2+WPA3"; break;
        default:                        authType = "unbekannt"; break;
      }

      int32_t rssi = WiFi.RSSI(i);
      int quality = constrain(2 * (rssi + 100), 0, 100);
      netName.replace("\"", "\\\"");

      if (!firstItem) json += ",";
      firstItem = false;
      json += "{\"name\":\"" + netName + "\",\"encryption\":\"" + authType + "\",\"rssi\":" + String(rssi) + ",\"quality\":" + String(quality) + "}";
    }
  }
  WiFi.scanDelete();
  json += "]}";

  server.send(200, "application/json", json);
}

// =========================================================================
// NEUES CLIENT-WLAN (HEIMNETZ / CAMPINGPLATZ) SPEICHERN
// =========================================================================

// Übernimmt ausgewählte SSID und Passwort aus dem Formular, speichert sie und startet neu
void handleSaveWifiHome() {
  if (server.hasArg("ssid") && server.hasArg("pass")) {
    String newSsid = server.arg("ssid");
    String newPass = server.arg("pass");

    timeoutloop = millis();
    addOrUpdateSavedWifi(newSsid, newPass);

    server.send(200, "text/plain", "OK");
    delay(200);
    connectToSpecificSavedWifi(newSsid);
  } else {
    server.send(400, "text/plain", "Fehlerhafte Formulardaten!");
  }
}

void starteWLANundOTA() {
  if (wlanAktiv) return;
  D1_Println("--> Starte WLAN & OTA...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssids.c_str(), passwords.c_str());

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 6000) {
    delay(100);
    yield();
  }

  if (WiFi.status() == WL_CONNECTED) {
    homeNet = (ssids == Heimnetzwerk);
    D1_Print("--> WLAN verbunden! IP: ");
    D1_Println(WiFi.localIP());
  } else {
    // Fallback: Eigenen Access Point öffnen
    homeNet = false;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssidAp, wifiPassold.c_str());
    if (!repeaterAktiv) {
      dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
    }
    D1_Print("--> AP gestartet! IP: ");
    D1_Println(WiFi.softAPIP());
  }

  ArduinoOTA.setHostname(host_AP);
  ArduinoOTA.onStart([]() {
    otaLaeuft = true;
  });
  ArduinoOTA.onEnd([]()   {
    otaLaeuft = false;
  });
  ArduinoOTA.begin();

  server.begin();
  wlanAktiv = true;
  D1_Println("--> Webserver & OTA bereit.");
}


String buildSavedWifiJson() {
  String activeSsid = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : "";
  String activeIp   = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : "---";
  activeSsid.replace("\"", "\\\"");
  String json = "{\"active_ssid\":\"" + activeSsid + "\",\"active_ip\":\"" + activeIp + "\",\"saved\":[";
  for (uint8_t i = 0; i < savedWifiCount; i++) {
    String s = savedWifis[i].ssid;
    s.replace("\"", "\\\"");
    if (i > 0) json += ",";
    json += "{\"ssid\":\"" + s + "\"}";
  }
  json += "]}";
  return json;
}

void handleGetWifiList() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send(200, "application/json", buildSavedWifiJson());
}

void handleDeleteWifi() {
  if (server.hasArg("ssid")) {
    String delSsid = server.arg("ssid");
    bool wasConnected = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == delSsid);
    if (deleteSavedWifi(delSsid)) {
      if (wasConnected) WiFi.disconnect();
      server.send(200, "application/json", "{\"status\":\"deleted\"}");
      return;
    }
  }
  server.send(400, "application/json", "{\"status\":\"error\"}");
}

void handleConnectSavedWifi() {
  if (server.hasArg("ssid")) {
    String target = server.arg("ssid");
    server.send(200, "application/json", "{\"status\":\"connecting\"}");
    delay(100);
    connectToSpecificSavedWifi(target);
    return;
  }
  server.send(400, "application/json", "{\"status\":\"error\"}");
}
