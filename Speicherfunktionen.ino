extern uint8_t uiColorR, uiColorG, uiColorB, uiBrightness;

void addOrUpdateSavedWifi(const String& newSsid, const String& newPass) {
  if (newSsid.length() == 0) return;
  for (uint8_t i = 0; i < savedWifiCount; i++) {
    if (savedWifis[i].ssid == newSsid) {
      savedWifis[i].pass = newPass;
      ssids = newSsid;
      passwords = newPass;
      writeMemory();
      return;
    }
  }
  if (savedWifiCount < MAX_SAVED_WIFI) {
    savedWifis[savedWifiCount].ssid = newSsid;
    savedWifis[savedWifiCount].pass = newPass;
    savedWifiCount++;
  } else {
    uint8_t slot = (savedWifiCount > 1) ? 1 : 0;
    savedWifis[slot].ssid = newSsid;
    savedWifis[slot].pass = newPass;
  }
  ssids = newSsid;
  passwords = newPass;
  writeMemory();
}

bool deleteSavedWifi(const String& delSsid) {
  for (uint8_t i = 0; i < savedWifiCount; i++) {
    if (savedWifis[i].ssid == delSsid) {
      for (uint8_t j = i; j + 1 < savedWifiCount; j++) {
        savedWifis[j] = savedWifis[j + 1];
      }
      savedWifiCount--;
      savedWifis[savedWifiCount].ssid = "";
      savedWifis[savedWifiCount].pass = "";
      if (ssids == delSsid) {
        ssids = (savedWifiCount > 0) ? savedWifis[0].ssid : "";
        passwords = (savedWifiCount > 0) ? savedWifis[0].pass : "";
      }
      writeMemory();
      return true;
    }
  }
  return false;
}

//############################################
// Speicher schreiben und lesen (NVS-Flash via Preferences)
//############################################

void readMemory() {
  speicher.begin("credentials", true);

  // --- System- & Reset-Zähler ---
  Neustart = speicher.getInt("Neustart", 0);
  D1_Print("Neustart: ");
  D1_Println(Neustart);

  // --- WLAN-Zugangsdaten ---
  ssids = speicher.getString("ssid", "gvp-07932");
  D1_Print("ssid: ");
  D1_Println(ssids);

  Heimnetzwerk = speicher.getString("homenet", "gvp-07932");
  D1_Print("Heimnetzwerk: ");
  D1_Println(Heimnetzwerk);

  passwords = speicher.getString("password", "794832rk");
  D1_Print("password: ");
  D1_Println(passwords);

  savedWifiCount = speicher.getUChar("wifiCnt", 0);
  if (savedWifiCount > MAX_SAVED_WIFI) savedWifiCount = MAX_SAVED_WIFI;
  uint8_t validCount = 0;
  for (uint8_t i = 0; i < savedWifiCount; i++) {
    String s = speicher.getString(("wSsid" + String(i)).c_str(), "");
    String p = speicher.getString(("wPass" + String(i)).c_str(), "");
    if (s.length() > 0) {
      savedWifis[validCount].ssid = s;
      savedWifis[validCount].pass = p;
      validCount++;
    }
  }
  savedWifiCount = validCount;
  if (savedWifiCount == 0 && ssids.length() > 0) {
    savedWifis[0].ssid = ssids;
    savedWifis[0].pass = passwords;
    savedWifiCount = 1;
  }


  // --- Benutzeroberfläche & Web-Farben ---
  hintergrundFarbeW = speicher.getString("hFarbeWeb", "#000000");
  D1_Print("Hintergrundfarbe: ");
  D1_Println(hintergrundFarbeW);

  buttonFarbeW = speicher.getString("bFarbeWeb", "#008A10");
  D1_Print("Buttonfarbe: ");
  D1_Println(buttonFarbeW);

  schriftFarbeW = speicher.getString("sFarbeWeb", "#FFFFFF");
  D1_Print("Schriftfarbe: ");
  D1_Println(schriftFarbeW);

  resets = speicher.getInt("resets", 0);
  D1_Print("Resets: ");
  D1_Println(resets);

  // --- Zuletzt bekannte Systemzeit ---
  tagR = speicher.getInt("tagR", 1);
  monatR = speicher.getInt("monatR", 1);
  jahrR = speicher.getInt("jahrR", 1970);
  stdR = speicher.getInt("stdR", 1);
  minR = speicher.getInt("minR", 1);
  secR = speicher.getInt("secR", 1);

  // --- Sicherheit & Passwörter ---
  wifiPassold = speicher.getString("wifiold", "00000000");
  adminPassold = speicher.getString("adminold", "00000000");

  // --- GPS-Heimatkoordinaten ---
  HOME_LAT = speicher.getDouble("homelat", 47.300216);
  HOME_LON = speicher.getDouble("homelong", 7.175342);

  // --- Fahrzeugabmessungen & Wasserwaagen-Kalibrierung ---
  radVH = speicher.getInt("xgyro", 0);
  radLR = speicher.getInt("ygyro", 0);

  // --- Filter, Display-Timeout & Sensor-Offsets ---
  FF = speicher.getInt("filter", 20);
  displayTimeout = speicher.getDouble("anzeigezeit", 10);
  x_corr = speicher.getDouble("x_corr", 0.0);
  y_corr = speicher.getDouble("y_corr", 0.0);

  messwertDifferenz = speicher.getDouble("messdiff", 0.03);
  if (isnan(messwertDifferenz)) messwertDifferenz = 0;

  // --- Zeitzone, Firmware-Grösse & Globales UI-Theme ---
  zeitZone = speicher.getInt("timezone", 1);
  sketchSizeold = speicher.getLong("sketchSize", 0);
  Version = speicher.getString("Version", "0");

  globalTheme = speicher.getInt("globalTheme", 3); // 0=16-Seg, 1=Analog, 2=Nixie, 3=Steampunk
  D1_Print("GlobalTheme: ");
  D1_Println(globalTheme);

  simBat = speicher.getUChar("simBat", 0);
  buzzerAktiv = speicher.getBool("buzzerAktiv", true);
  // --- LVGL Display-Farbe & Helligkeit ---
  uiColorR     = speicher.getUChar("uiColR", 255);
  uiColorG     = speicher.getUChar("uiColG", 0);
  uiColorB     = speicher.getUChar("uiColB", 0);
  uiBrightness = speicher.getUChar("uiBright", 100);

  speicher.end();
}

void writeMemory() {
  speicher.begin("credentials", false);

  speicher.putInt("Neustart", Neustart);
  speicher.putString("ssid", ssids);
  speicher.putString("homenet", Heimnetzwerk);
  speicher.putString("password", passwords);

  speicher.putUChar("wifiCnt", savedWifiCount);
  for (uint8_t i = 0; i < MAX_SAVED_WIFI; i++) {
    if (i < savedWifiCount) {
      speicher.putString(("wSsid" + String(i)).c_str(), savedWifis[i].ssid);
      speicher.putString(("wPass" + String(i)).c_str(), savedWifis[i].pass);
    } else {
      speicher.remove(("wSsid" + String(i)).c_str());
      speicher.remove(("wPass" + String(i)).c_str());
    }
  }

  speicher.putString("hFarbeWeb", hintergrundFarbeW);
  speicher.putString("bFarbeWeb", buttonFarbeW);
  speicher.putString("sFarbeWeb", schriftFarbeW);
  speicher.putInt("resets", resets);

  speicher.putInt("tagR", tagR);
  speicher.putInt("monatR", monatR);
  speicher.putInt("jahrR", jahrR);
  speicher.putInt("stdR", stdR);
  speicher.putInt("minR", minR);
  speicher.putInt("secR", secR);
  speicher.putInt("timezone", zeitZone);

  speicher.putString("wifiold", wifiPassold);
  speicher.putDouble("homelat", HOME_LAT);
  speicher.putDouble("homelong", HOME_LON);
  speicher.putString("adminold", adminPassold);

  speicher.putInt("filter", FF);
  speicher.putDouble("anzeigezeit", displayTimeout);
  speicher.putInt("ygyro", radLR);
  speicher.putInt("xgyro", radVH);
  speicher.putInt("globalTheme", globalTheme);

  if (wasserWaageSave != 0) {
    speicher.putDouble("x_corr", x_corr);
    speicher.putDouble("y_corr", y_corr);
  }

  speicher.putDouble("messdiff", messwertDifferenz);
  speicher.putUChar("simBat", simBat);
  speicher.putBool("buzzerAktiv", buzzerAktiv);

  // --- LVGL Display-Farbe & Helligkeit ---
  speicher.putUChar("uiColR", uiColorR);
  speicher.putUChar("uiColG", uiColorG);
  speicher.putUChar("uiColB", uiColorB);
  speicher.putUChar("uiBright", uiBrightness);
  speicher.end();
}
