extern bool connectToSpecificSavedWifi(const String& targetSsid);
extern bool repeaterAktiv;

void handleSaveWiFi() {
  if (!server.hasArg("old_pwd") || !server.hasArg("new_pwd") || !server.hasArg("new_pwd2")) {
    server.send(400, "text/plain", "Fehlerhafte Formulardaten empfangen!");
    return;
  }
  String oldP = server.arg("old_pwd"), newP = server.arg("new_pwd"), newP2 = server.arg("new_pwd2");
  if (oldP != wifiPassold || newP != newP2 || newP.length() < 8) {
    String msg = (oldP != wifiPassold) ? "Altes Passwort falsch!" : (newP != newP2) ? "Passwoerter ungleich!" : "Mindestens 8 Zeichen!";
    server.send(200, "text/html", "<!DOCTYPE html><html><meta charset='UTF-8'><script>alert('" + msg + "');window.location.href='/wifi';</script></html>");
    return;
  }
  wifiPassold = newP;
  writeMemory();
  server.send(200, "text/html", "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><link rel='stylesheet' href='/f.css'></head><body><div class='form-group' style='text-align:center;margin:20% auto;width:280px;padding:25px;border-radius:30px;'><h1>Neustart laeuft</h1><p>WiFi-Passwort gespeichert...</p></div><script>setTimeout(()=>location.href='/',4000);</script></body></html>");
  delay(50);
  ESP.restart();
}

void handleGetCurrentSSID() {
  String s = ssids; s.replace("\"", "\\\"");
  server.send(200, "application/json", "{\"current_ssid\":\"" + s + "\"}");
}

String buildScannedWifiJson() {
  String cur = ssids; cur.replace("\"", "\\\"");
  int cnt = WiFi.scanComplete();

  if (cnt == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true); // Asynchronen Scan im Hintergrund starten!
    return "{\"scanning\":true,\"current_ssid\":\"" + cur + "\",\"networks\":[]}";
  }
  if (cnt == WIFI_SCAN_RUNNING) {
    return "{\"scanning\":true,\"current_ssid\":\"" + cur + "\",\"networks\":[]}";
  }

  String out = "{\"scanning\":false,\"current_ssid\":\"" + cur + "\",\"networks\":[";
  if (cnt > 0) {
    int order[cnt];
    for (int i = 0; i < cnt; ++i) order[i] = i;
    for (int i = 0; i < cnt - 1; ++i) {
      for (int j = i + 1; j < cnt; ++j) {
        if (WiFi.RSSI(order[j]) > WiFi.RSSI(order[i])) { int t = order[i]; order[i] = order[j]; order[j] = t; }
      }
    }
    bool first = true;
    int added = 0;
    for (int k = 0; k < cnt; ++k) {
      int i = order[k];
      String name = WiFi.SSID(i);
      if (name.length() == 0) continue;
      bool dup = false;
      for (int p = 0; p < k; ++p) if (WiFi.SSID(order[p]) == name) { dup = true; break; }
      if (dup) continue;

      String enc = "unbekannt";
      switch (WiFi.encryptionType(i)) {
        case WIFI_AUTH_OPEN: enc = "offen"; break;
        case WIFI_AUTH_WEP: enc = "WEP"; break;
        case WIFI_AUTH_WPA_PSK: enc = "WPA"; break;
        case WIFI_AUTH_WPA2_PSK: enc = "WPA2"; break;
        case WIFI_AUTH_WPA_WPA2_PSK: enc = "WPA+WPA2"; break;
        case WIFI_AUTH_WPA3_PSK: enc = "WPA3"; break;
        case WIFI_AUTH_WPA2_WPA3_PSK: enc = "WPA2+WPA3"; break;
        default: break;
      }
      int32_t dbm = WiFi.RSSI(i);
      int pct = constrain(2 * (dbm + 100), 0, 100);
      name.replace("\"", "\\\"");
      if (!first) out += ",";
      first = false;
      out += "{\"name\":\"" + name + "\",\"encryption\":\"" + enc + "\",\"q\":" + String(pct) + "}";
      added++;
      if (added >= 6) break;
    }
  }
  WiFi.scanDelete();
  return out + "]}";
}

void handleScanWifiNetze() {
  server.send(200, "application/json", buildScannedWifiJson());
}

void handleSaveWifiHome() {
  if (server.hasArg("ssid") && server.hasArg("pass")) {
    String s = server.arg("ssid"), p = server.arg("pass");
    timeoutloop = millis();
    addOrUpdateSavedWifi(s, p);
    server.send(200, "text/plain", "OK");
    delay(200);
    connectToSpecificSavedWifi(s);
  } else {
    server.send(400, "text/plain", "Fehlerhafte Formulardaten!");
  }
}

void starteWLANundOTA() {
  if (wlanAktiv) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssids.c_str(), passwords.c_str());
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 6000) {
    delay(100);
    yield();
  }
  if (WiFi.status() == WL_CONNECTED) {
    homeNet = (ssids == Heimnetzwerk);
  } else {
    homeNet = false;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssidAp, wifiPassold.c_str());
    if (!repeaterAktiv) dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
  }
  ArduinoOTA.setHostname(host_AP);
  ArduinoOTA.onStart([]() {
    otaLaeuft = true;
  });
  ArduinoOTA.onEnd([]() {
    otaLaeuft = false;
  });
  ArduinoOTA.begin();
  server.begin();
  wlanAktiv = true;
}

String buildSavedWifiJson() {
  String actSsid = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : "";
  String actIp   = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : "---";
  actSsid.replace("\"", "\\\"");
  String out = "{\"active_ssid\":\"" + actSsid + "\",\"active_ip\":\"" + actIp + "\",\"saved\":[";
  for (uint8_t i = 0; i < savedWifiCount; i++) {
    String s = savedWifis[i].ssid; s.replace("\"", "\\\"");
    if (i > 0) out += ",";
    out += "{\"ssid\":\"" + s + "\"}";
  }
  return out + "]}";
}

void handleGetWifiList() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send(200, "application/json", buildSavedWifiJson());
}

void handleDeleteWifi() {
  if (server.hasArg("ssid")) {
    String del = server.arg("ssid");
    bool wasConn = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == del);
    if (deleteSavedWifi(del)) {
      if (wasConn) WiFi.disconnect();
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
