// =========================================================================
// BLUETOOTH LOW ENERGY (BLE) API-BRÜCKE FÜR ALLE WEB-ENDPUNKTE
// =========================================================================
extern String buildSavedWifiJson();
extern bool connectToSpecificSavedWifi(const String& targetSsid);

// Vollständiger URL-Decoder (wandelt %23 -> #, %40 -> @, + -> Leerzeichen usw. um)
String bleUrlDecode(const String& str) {
  String decoded = "";
  char temp[] = "0x00";
  unsigned int len = str.length();
  for (unsigned int i = 0; i < len; i++) {
    char c = str.charAt(i);
    if (c == '+') {
      decoded += ' ';
    } else if (c == '%' && i + 2 < len) {
      temp[2] = str.charAt(i + 1);
      temp[3] = str.charAt(i + 2);
      decoded += (char)strtol(temp, NULL, 16);
      i += 2;
    } else {
      decoded += c;
    }
  }
  return decoded;
}

// Extrahiert und decodiert einen Parameter aus der BLE-URI
String getBleParam(const String& uri, const String& key) {
  int qPos = uri.indexOf('?');
  if (qPos == -1) return "";
  String query = "&" + uri.substring(qPos + 1) + "&";
  String searchKey = "&" + key + "=";
  int start = query.indexOf(searchKey);
  if (start == -1) return "";
  start += searchKey.length();
  int end = query.indexOf('&', start);
  return bleUrlDecode(query.substring(start, end));
}

bool hasBleParam(const String& uri, const String& key) {
  int qPos = uri.indexOf('?');
  if (qPos == -1) return false;
  String query = "&" + uri.substring(qPos + 1);
  return (query.indexOf("&" + key + "=") != -1);
}

// Baut CSV-Verlaufsdaten als JSON für BLE zusammen
String buildCsvJsonForBle(const char* csvPath, const char* k1, const char* k2, const char* k3, bool hasThirdCol, int maxRows) {
  String out = "[";
  bool first = true;
  int count = 0;

  if (LittleFS.exists(csvPath)) {
    File file = LittleFS.open(csvPath, "r");
    if (file) {
      char lineBuf[160];
      while (file.available() && count < maxRows) {
        int len = file.readBytesUntil('\n', lineBuf, sizeof(lineBuf) - 1);
        lineBuf[len] = '\0';
        String line = String(lineBuf);
        line.trim();
        line.replace("\r", "");
        if (line.length() < 12) continue;

        int s1 = line.indexOf(';');
        int s2 = line.indexOf(';', s1 + 1);
        int s3 = hasThirdCol ? line.indexOf(';', s2 + 1) : -1;

        if (s1 != -1 && s2 != -1 && (!hasThirdCol || s3 != -1)) {
          String t = line.substring(0, s1);
          String v1 = line.substring(s1 + 1, s2);
          String v2 = hasThirdCol ? line.substring(s2 + 1, s3) : line.substring(s2 + 1);
          String v3 = hasThirdCol ? line.substring(s3 + 1) : "";
          t.trim(); v1.trim(); v2.trim(); v3.trim();

          if (v1.equalsIgnoreCase("nan") || v2.equalsIgnoreCase("nan")) continue;

          if (!first) out += ",";
          if (hasThirdCol) {
            out += "{\"" + String(k1) + "\":\"" + t + "\",\"" + String(k2) + "\":" + v1 + ",\"" + String(k3) + "\":" + v2 + ",\"d\":" + v3 + "}";
          } else {
            out += "{\"" + String(k1) + "\":\"" + t + "\",\"" + String(k2) + "\":" + v1 + ",\"" + String(k3) + "\":" + v2 + "}";
          }
          first = false;
          count++;
        }
      }
      file.close();
    }
  }
  out += "]";
  return out;
}

// =========================================================================
// HAUPT-VERTEILER FÜR ALLE BLUETOOTH-BEFEHLE AUS DER APP
// =========================================================================
String handleWomoApiRequest(const String& uri) {
  D1_Print("[BLE-API] Anfrage: ");
  D1_Println(uri);

  // 1. Live-Sensordaten
  if (uri.startsWith("/liveData")) {
    lastMPUWebAccess = millis();
    woKeilen();
    return "{\"x\":" + String(x, 2) + ",\"y\":" + String(y, 2) +
           ",\"vh_cm\":" + String((int32_t)cm_Abweichung_VH) +
           ",\"lr_cm\":" + String((int32_t)cm_Abweichung_LR) +
           ",\"hinweis\":\"" + keilenWo + "\"}";
  }

  if (uri.startsWith("/gps"))       return readGPS();
  if (uri.startsWith("/batterien")) return readBatterie();

  if (uri.startsWith("/liveKlima")) {
    lastDHTWebAccess = millis();
    return buildCsvJsonForBle(LIVE_CSV_PATH, "time", "t", "h", true, 120);
  }

  if (uri.startsWith("/liveBatterie")) {
    return buildCsvJsonForBle(BAT_LIVE_CSV, "time", "v", "a", false, 288);
  }

  if (uri.startsWith("/api/bat-history")) {
    return buildCsvJsonForBle(BAT_TREND_CSV, "label", "b1", "b2", false, 336);
  }

  // 1a. CO und CO2 Sensoren + Klima (inkl. Luftdruck & VOC) abfragen
  if (uri.startsWith("/liveWohnraum")) {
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
    return json;
  }

  // 2. Zeit, System-Meldungen & Theme
  if (uri.startsWith("/getDateTime")) {
    char timeBuffer[100];
    snprintf(timeBuffer, sizeof(timeBuffer), "{\"date\":\"%02i.%02i.%04i\",\"time\":\"%02i:%02i:%02i\",\"version\":\"%s\"}",
             tagR, monatR, jahrR, stdR, minR, secR, Version.c_str());
    return String(timeBuffer);
  }

  if (uri.startsWith("/api/get-system-messages")) {
    return sysSetupLogJson;
  }

  if (uri.startsWith("/api/getTheme")) {
    return "{\"theme\":" + String(globalTheme) + "}";
  }

  if (uri.startsWith("/api/setTheme")) {
    if (hasBleParam(uri, "theme")) {
      globalTheme = getBleParam(uri, "theme").toInt();
      writeMemory();
    }
    return "{\"status\":\"ok\",\"theme\":" + String(globalTheme) + "}";
  }

  // 3. Farben lesen & speichern
  if (uri.startsWith("/getLiveColors")) {
    return "{\"bg\":\"" + hintergrundFarbeW + "\",\"text\":\"" + schriftFarbeW + "\",\"btn\":\"" + buttonFarbeW + "\"}";
  }

  if (uri.startsWith("/farbenPage.html")) {
    bool changed = false;
    if (hasBleParam(uri, "favcolor"))     {
      hintergrundFarbeW = getBleParam(uri, "favcolor");
      changed = true;
    }
    if (hasBleParam(uri, "favcolors"))    {
      schriftFarbeW     = getBleParam(uri, "favcolors");
      changed = true;
    }
    if (hasBleParam(uri, "buttoncolors")) {
      buttonFarbeW      = getBleParam(uri, "buttoncolors");
      changed = true;
    }
    if (changed) {
      writeMemory();
      D1_Println("[BLE-API] Neue Farben gespeichert!");
    }
    return "{\"status\":\"saved\",\"bg\":\"" + hintergrundFarbeW + "\",\"text\":\"" + schriftFarbeW + "\",\"btn\":\"" + buttonFarbeW + "\"}";
  }

  // 4. Wasserwaage nullen
  if (uri.startsWith("/setZero")) {
    kalibriereWasserwaage();
    return "{\"status\":\"kalibriert\"}";
  }

  // 5. Heimatkoordinaten
  if (uri.startsWith("/api/get-home-coords")) {
    readGPS();
    return "{\"HOME_LAT\":" + String(HOME_LAT, 5) + ",\"HOME_LON\":" + String(HOME_LON, 5) +
           ",\"lati\":" + String(lati, 5) + ",\"longi\":" + String(longi, 5) + "}";
  }

  if (uri.startsWith("/api/save-home-coords")) {
    if (hasBleParam(uri, "HOME_LAT")) HOME_LAT = getBleParam(uri, "HOME_LAT").toDouble();
    if (hasBleParam(uri, "HOME_LON")) HOME_LON = getBleParam(uri, "HOME_LON").toDouble();
    writeMemory();
    D1_Println("[BLE-API] Heimkoordinaten gespeichert!");
    return "{\"status\":\"success\"}";
  }

  // 6. WLAN-Verwaltung
  if (uri.startsWith("/getCurrentSSID")) {
    String safeSsid = ssids;
    safeSsid.replace("\"", "\\\"");
    return "{\"current_ssid\":\"" + safeSsid + "\"}";
  }

  if (uri.startsWith("/scanWifiNetze")) {
    D1_Println("[BLE-API] Starte WLAN-Scan...");
    WiFi.scanDelete();
    int n = WiFi.scanNetworks(false, false, false, 120);

    String safeCurrent = ssids;
    safeCurrent.replace("\"", "\\\"");
    String json = "{\"current_ssid\":\"" + safeCurrent + "\",\"networks\":[";

    if (n > 0) {
      for (int i = 0; i < n; ++i) {
        String authType;
        switch (WiFi.encryptionType(i)) {
          case WIFI_AUTH_OPEN:            authType = "offen"; break;
          case WIFI_AUTH_WEP:             authType = "WEP"; break;
          case WIFI_AUTH_WPA_PSK:         authType = "WPA"; break;
          case WIFI_AUTH_WPA2_PSK:        authType = "WPA2"; break;
          case WIFI_AUTH_WPA_WPA2_PSK:    authType = "WPA+WPA2"; break;
          case WIFI_AUTH_WPA3_PSK:        authType = "WPA3"; break;
          case WIFI_AUTH_WPA2_WPA3_PSK:   authType = "WPA2+WPA3"; break;
          default:                        authType = "WPA2"; break;
        }

        String netName = WiFi.SSID(i);
        if (netName.length() == 0) continue;
        netName.replace("\"", "\\\"");

        if (json.charAt(json.length() - 1) != '[') json += ",";
        json += "{\"name\":\"" + netName + "\",\"encryption\":\"" + authType + "\"}";
      }
    }
    WiFi.scanDelete();
    json += "]}";
    D1_Printf("[BLE-API] WLAN-Scan fertig: %d Netze gefunden.\r\n", n);
    return json;
  }
  if (uri.startsWith("/api/wifi-connect")) {
    String target = getBleParam(uri, "ssid");
    bool ok = connectToSpecificSavedWifi(target);
    return ok ? "{\"status\":\"connected\"}" : "{\"status\":\"failed\"}";
  }


  if (uri.startsWith("/api/ble-clear-bonds")) {
    if (hasBleParam(uri, "password") && getBleParam(uri, "password") == adminPassold) {
      NimBLEDevice::deleteAllBonds();
      D1_Println("[BLE-API] Alle BLE-Kopplungen geloescht!");
      return "{\"status\":\"bonds_cleared\"}";
    }
    return "{\"error\":\"Passwort falsch\"}";
  }

  if (uri.startsWith("/saveWifiHome")) {
    if (hasBleParam(uri, "ssid") && hasBleParam(uri, "pass")) {
      String newSsid = getBleParam(uri, "ssid");
      String newPass = getBleParam(uri, "pass");
      addOrUpdateSavedWifi(newSsid, newPass);
      connectToSpecificSavedWifi(newSsid);
      return "OK";
    }
    return "{\"status\":\"error\"}";
  }

  if (uri.startsWith("/api/wifi-list")) {
    return buildSavedWifiJson();
  }
  if (uri.startsWith("/api/wifi-delete")) {
    String delSsid = getBleParam(uri, "ssid");
    bool wasConnected = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == delSsid);
    if (deleteSavedWifi(delSsid)) {
      if (wasConnected) WiFi.disconnect();
      return "{\"status\":\"deleted\"}";
    }
    return "{\"status\":\"error\"}";
  }

  if (uri.startsWith("/savewifi")) {
    String oldP = getBleParam(uri, "old_pwd");
    String newP = getBleParam(uri, "new_pwd");
    if (oldP == wifiPassold && newP.length() >= 8) {
      wifiPassold = newP;
      writeMemory();
      return "OK";
    }
    return "{\"status\":\"error\"}";
  }

  // 7. Admin-Login, Einstellungen, Admin-Passwort & System-Reset
  if (uri.startsWith("/api/login")) {
    String pw = getBleParam(uri, "password");
    if (pw == adminPassold) {
      adminZugriffErlaubt = true;
      D1_Println("[BLE-API] Admin-Login erfolgreich!");
      return "{\"status\":\"success\"}";
    }
    adminZugriffErlaubt = false;
    D1_Println("[BLE-API] Admin-Login fehlgeschlagen!");
    return "{\"status\":\"failed\"}";
  }

  if (uri.startsWith("/logout")) {
    adminZugriffErlaubt = false;
    D1_Println("[BLE-API] Admin ausgeloggt.");
    return "{\"status\":\"logged_out\"}";
  }

  if (uri.startsWith("/api/values")) {
    if (!adminZugriffErlaubt) return "{}";
    return "{\"FF\":" + String(FF) + ",\"displayTimeout\":" + String(displayTimeout) +
           ",\"zeitZone\":" + String(zeitZone) + ",\"radHV\":" + String(radVH) +
           ",\"radLR\":" + String(radLR) + ",\"messwertDifferenz\":" + String(messwertDifferenz, 2) +
           ",\"simBat\":" + String(simBat) +
           ",\"buzzerAktiv\":" + String(buzzerAktiv ? 1 : 0) + "}";
  }

  if (uri.startsWith("/api/save")) {

    if (hasBleParam(uri, "FF"))                FF = getBleParam(uri, "FF").toInt();
    if (hasBleParam(uri, "displayTimeout"))    displayTimeout = getBleParam(uri, "displayTimeout").toInt();
    if (hasBleParam(uri, "zeitZone"))          zeitZone = getBleParam(uri, "zeitZone").toInt();
    if (hasBleParam(uri, "radHV"))             radVH = getBleParam(uri, "radHV").toInt();
    if (hasBleParam(uri, "radLR"))             radLR = getBleParam(uri, "radLR").toInt();
    if (hasBleParam(uri, "messwertDifferenz")) messwertDifferenz = getBleParam(uri, "messwertDifferenz").toFloat();
    if (hasBleParam(uri, "simBat")) {
      simBat = getBleParam(uri, "simBat").toInt();
      simInitialisiert = false;
    }
    if (hasBleParam(uri, "buzzerAktiv")) {
      buzzerAktiv = (getBleParam(uri, "buzzerAktiv").toInt() == 1);
      if (!buzzerAktiv) digitalWrite(buzzerPin, LOW);
    }
    writeMemory();
    D1_Println("[BLE-API] Admin-Einstellungen im Flash gespeichert!");
    return "{\"status\":\"success\"}";
  }

  if (uri.startsWith("/api/change-password")) {
    if (!adminZugriffErlaubt) return "{\"error\":\"Nicht angemeldet\"}";
    String oldPwd = hasBleParam(uri, "old_pwd") ? getBleParam(uri, "old_pwd") : getBleParam(uri, "oldPassword");
    String newPwd = hasBleParam(uri, "new_pwd") ? getBleParam(uri, "new_pwd") : getBleParam(uri, "newPassword");
    if (oldPwd != "" && newPwd != "" && oldPwd == adminPassold) {
      adminPassold = newPwd;
      writeMemory();
      adminZugriffErlaubt = false;
      D1_Println("[BLE-API] Admin-Passwort geaendert!");
      return "OK";
    }
    return "{\"error\":\"Falsches altes Passwort\"}";
  }

  if (uri.startsWith("/api/execute-system-reset")) {
    if (hasBleParam(uri, "password") && getBleParam(uri, "password") == adminPassold) {
      resets = 0;
      writeMemory();
      adminZugriffErlaubt = false;
      D1_Println("[BLE-API] Reset-Zaehler auf 0 gesetzt!");
      return "OK";
    }
    return "{\"error\":\"Passwort falsch\"}";
  }

  return "{\"status\":\"ok\"}";
}
