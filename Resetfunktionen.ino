// =========================================================================
// ZEITKORREKTUR & DATUMS-/ZEIT-FORMATIERUNG
// =========================================================================

#include <NimBLEDevice.h>

void resetAllSettings(bool resetData, bool clearBleBonds) {
  // 1. Optional alle Einstellungen auf Werkseinstellungen zurücksetzen
  if (resetData) {
    ssids             = "gvp-07932";
    Heimnetzwerk      = "gvp-07932";
    passwords         = "794832rk";
    hintergrundFarbeW = "#000000";
    buttonFarbeW      = "#008A10";
    schriftFarbeW     = "#FFFFFF";
    wifiPassold       = "00000000";
    adminPassold      = "00000000";
    HOME_LAT          = 47.300216;
    HOME_LON          = 7.175342;
    radVH             = 3420;
    radLR             = 1420;
    FF                = 20;
    displayTimeout    = 10;
    x_corr            = 0.0;
    y_corr            = 0.0;
    messwertDifferenz = 0.03;
    zeitZone          = 1;
    globalTheme       = 3;
    simBat            = 0;
    buzzerAktiv       = true;

    uiColorR          = 255;
    uiColorG          = 0;
    uiColorB          = 0;
    uiBrightness      = 100;

    wasserWaageSave   = 1;
    writeMemory();
    wasserWaageSave   = 0;
  }

  // 2. Optional alle gekoppelten NimBLE-Geräte löschen
  if (clearBleBonds) {
    NimBLEDevice::deleteAllBonds();
  }

  delay(300);
  ESP.restart();
}



// Normalisiert die Stundenangabe auf 0..23 Uhr und formatiert Datum sowie Uhrzeit als C-Strings
void checkZero()
{
  // --- 1. Stundenüberlauf über Mitternacht abfangen ---
  if (stdR >= 24)
  {
    stdR = stdR % 24;                                // Werte >= 24 (z. B. 25 Uhr durch Zeitzone +1) auf 0..23 zurückführen
  }
  else if (stdR < 0)
  {
    stdR += 24;                                      // Negative Stundenwerte (z. B. -1 durch negative Zeitzone) auf 23 Uhr korrigieren
  }

  // --- 2. Globale Zeichenpuffer für Datum und Uhrzeit formatieren ---
  // Datum im Format "TT.MM.JJJJ" mit führenden Nullen schreiben (z. B. "15.11.2026")
  snprintf(dataDate, sizeof(dataDate), "%02d.%02d.%4d", tagR, monatR, jahrR);

  // Uhrzeit im Format "HH:MM:SS" mit führenden Nullen schreiben (z. B. "06:42:05")
  snprintf(dataTime, sizeof(dataTime), "%02d:%02d:%02d", stdR, minR, secR);
}
