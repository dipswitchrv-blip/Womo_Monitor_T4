// =========================================================================
// WLAN-VERBINDUNGSAUFBAU (CLIENT + AP-REPEATER/NAPT + AUTO-ROAMING)
// =========================================================================
#include <ESPmDNS.h>
//#include <lwip/napt.h>
//v#include <lwip/dns.h>

extern DNSServer dnsServer;
bool repeaterAktiv = false;

// Aktiviert oder deaktiviert die Internet-Weiterleitung (NAT) für AP-Clients
void updateWifiRepeaterMode(bool enableInternet) {
  if (enableInternet) {
    // Öffentlichen DNS-Server (8.8.8.8) per DHCP an verbundene AP-Clients (fixes Handy) übergeben
    WiFi.softAPConfig(
      IPAddress(192, 168, 4, 1),
      IPAddress(192, 168, 4, 1),
      IPAddress(255, 255, 255, 0),
      IPAddress(192, 168, 4, 2),
      IPAddress(8, 8, 8, 8)
    );
    WiFi.AP.enableNAPT(true);
    dnsServer.stop(); // Captive-Portal-Umleitung pausieren, damit Internet-Domains durchgehen
    repeaterAktiv = true;
    D1_Println("[Repeater] NAPT-Internetweiterleitung fuer AP-Clients AKTIVIERT.");
  } else {
    WiFi.AP.enableNAPT(false);
    dnsServer.start(53, "*", WiFi.softAPIP()); // Ohne Internet wieder lokales Captive Portal aktivieren
    repeaterAktiv = false;
    D1_Println("[Repeater] Kein externes WLAN -> AP im lokalen Portal-Modus.");
  }
}

// Scannt die Umgebung, sucht das stärkste bekannte WLAN aus savedWifis[] und verbindet sich
bool connectToBestSavedWifi(bool withLvglYield) {
  if (savedWifiCount == 0) return false;

  int numNetworks = WiFi.scanNetworks();
  if (numNetworks <= 0) {
    WiFi.scanDelete();
    return false;
  }

  int bestIdx = -1;
  int32_t bestRssi = -999;

  for (int i = 0; i < numNetworks; ++i) {
    String foundSsid = WiFi.SSID(i);
    int32_t rssi = WiFi.RSSI(i);
    for (uint8_t s = 0; s < savedWifiCount; ++s) {
      if (savedWifis[s].ssid == foundSsid && rssi > bestRssi) {
        bestRssi = rssi;
        bestIdx = s;
      }
    }
  }
  WiFi.scanDelete();

  if (bestIdx < 0) return false;

  ssids = savedWifis[bestIdx].ssid;
  passwords = savedWifis[bestIdx].pass;
  homeNet = (ssids == Heimnetzwerk) ? 1 : 0;

  if (ssids == Heimnetzwerk) {
    IPAddress local_IP(192, 168, 1, 211);
    IPAddress gateway(192, 168, 1, 1);
    IPAddress subnet(255, 255, 255, 0);
    IPAddress primaryDNS(192, 168, 1, 1);
    WiFi.config(local_IP, gateway, subnet, primaryDNS);
  } else {
    WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  }

  D1_Print("--> Verbinde mit gespeichertem WLAN: ");
  D1_Println(ssids);
  WiFi.begin(ssids.c_str(), passwords.c_str());

  uint8_t timeout = 0;
  while (WiFi.status() != WL_CONNECTED && timeout <= 40) {
    if (withLvglYield) lv_timer_handler();
    delay(200);
    timeout++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    MDNS.end();
    delay(100);
    WiFi.setHostname("womo");
    if (MDNS.begin("womo")) {
      MDNS.addService("http", "tcp", 80);
    }

    updateWifiRepeaterMode(true);
    return true;
  }
  return false;
}

// Wird in backgroundTask (Core 0) aufgerufen: wechselt automatisch aufs nächste Netz, wenn eines wegfällt
void updateWiFiRoaming() {
  static unsigned long lastRoamingScan = 0;
  if (!wlanAktiv) return;

  if (WiFi.status() == WL_CONNECTED) {
    if (!repeaterAktiv) updateWifiRepeaterMode(true);
    return;
  }

  if (repeaterAktiv) {
    updateWifiRepeaterMode(false);
  }

  if (millis() - lastRoamingScan >= 15000) {
    lastRoamingScan = millis();
    D1_Println("[WiFi-Roaming] Verbindung verloren -> suche bekanntes Ersatz-WLAN...");
    if (connectToBestSavedWifi(false)) {
      D1_Print("[WiFi-Roaming] Neu verbunden mit: ");
      D1_Print(ssids);
      D1_Print(" | IP: ");
      D1_Println(WiFi.localIP());
      systemMessageW("WLAN-Roaming", "Verbunden mit " + ssids, WiFi.localIP().toString());
    }
  }
}

void Connect() {
  D1_Println("Starte WLAN-Initialisierung...");
  systemMessageW("WLAN", "Initialisierung gestartet", "");

  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_AP_STA);

  // Eigenen Access Point immer parallel starten
  WiFi.softAP(ssidAp, wifiPassold.c_str());
  delay(100);
  D1_Print("Access Point aktiv: ");
  D1_Print(ssidAp);
  D1_Print(" | AP-IP: ");
  D1_Println(WiFi.softAPIP());

  // Alle gespeicherten Netzwerke prüfen und mit dem stärksten verfügbaren verbinden
  if (connectToBestSavedWifi(true)) {
    D1_Print("WLAN erfolgreich verbunden! SSID: ");
    D1_Print(ssids);
    D1_Print(" | Client-IP: ");
    D1_Println(WiFi.localIP());
    systemMessageW("WLAN", "Verbunden mit " + ssids, WiFi.localIP().toString());
  } else {
    homeNet = 0;
    updateWifiRepeaterMode(false);
    D1_Println("Kein bekanntes WLAN in Reichweite -> laeuft im reinen AP-Modus (auto-roaming aktiv).");
    systemMessageW("WLAN", "Kein bekanntes WLAN gefunden", "AP-Modus aktiv");
  }
  ArduinoOTA.setHostname("womo");
  ArduinoOTA.begin();
  server.begin();
  wlanAktiv = true;
}

bool connectToSpecificSavedWifi(const String& targetSsid) {
  for (uint8_t s = 0; s < savedWifiCount; ++s) {
    if (savedWifis[s].ssid == targetSsid) {
      ssids = savedWifis[s].ssid;
      passwords = savedWifis[s].pass;
      homeNet = (ssids == Heimnetzwerk) ? 1 : 0;

      WiFi.disconnect();
      delay(100);

      if (ssids == Heimnetzwerk) {
        WiFi.config(IPAddress(192, 168, 1, 211), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0), IPAddress(192, 168, 1, 1));
      } else {
        WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
      }

      WiFi.begin(ssids.c_str(), passwords.c_str());
      uint8_t timeout = 0;
      while (WiFi.status() != WL_CONNECTED && timeout <= 40) {
        delay(200);
        timeout++;
      }
      if (WiFi.status() == WL_CONNECTED) {
        MDNS.end();
        delay(100);
        WiFi.setHostname("womo");
        if (MDNS.begin("womo")) {
          MDNS.addService("http", "tcp", 80);
        }

        updateWifiRepeaterMode(true);
        // Ausgewähltes WLAN an Position 0 (höchste Priorität) schieben
        if (s > 0) {
          SavedWifiNet chosen = savedWifis[s];
          for (uint8_t j = s; j > 0; j--) {
            savedWifis[j] = savedWifis[j - 1];
          }
          savedWifis[0] = chosen;
        }
        writeMemory();
        return true;
      }
    }
  }
  updateWifiRepeaterMode(false);
  return false;
}
