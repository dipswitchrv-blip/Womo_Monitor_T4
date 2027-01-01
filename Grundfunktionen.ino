// =========================================================================
// GRUNDFUNKTIONEN & FILTER
// =========================================================================

// Externe Gas-Alarm-Variablen & Schwellen aus Womo_Monitor_T4.ino
extern bool scd40Vorhanden;
extern bool co2AlarmAktiv;
extern bool coAlarmAktiv;
extern bool gasAlarmAktiv;
extern bool gasAlarmQuittiert;
extern uint16_t co2Ppm;
extern float coPpm;
extern const uint16_t CO2_ALARM_PPM;
extern const float CO_STUFE1_PPM;
extern int coStatusIndex;
extern unsigned long coUeberschreitungStart;

// Lineare Kennlinien-Umrechnung mit Gleitkommazahlen (anders als Arduino map(), das Nachkommastellen abschneidet)
float mapfloat(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// Universeller rekursiver Tiefpassfilter (gleitender gewichteter Mittelwert) zur Signalglättung
float filternWert(float newVal, float &filtVal, unsigned int filterFaktor) {
  if (filterFaktor == 0 || filtVal == 0.0) {
    filtVal = newVal;
  } else {
    filtVal = ((filtVal * filterFaktor) + newVal) / (filterFaktor + 1);
  }
  return filtVal;
}

// =========================================================================
// SYSTEM-PROTOKOLL (JSON) & SCHWEIZER ZAHLENFORMATIERUNG
// =========================================================================

void systemMessageW(String titel, String nachricht, String zielURL) {
  if (titel == "" && nachricht == "") return;

  String neuerEintrag = "{\"titel\":\"" + titel + "\",\"nachricht\":\"" + nachricht + "\"}";

  if (sysSetupLogJson == "[]") {
    sysSetupLogJson = "[" + neuerEintrag + "]";
  } else {
    sysSetupLogJson = sysSetupLogJson.substring(0, sysSetupLogJson.length() - 1) + "," + neuerEintrag + "]";
  }

  D1_Print("Setup-Log registriert: "); D1_Println(titel);
}

String formatierteZahl(uint32_t wert) {
  String str = String(wert);
  int laenge = str.length();
  String ergebnis = "";

  for (int i = 0; i < laenge; i++) {
    if (i > 0 && (laenge - i) % 3 == 0) {
      ergebnis += "'";
    }
    ergebnis += str[i];
  }
  return ergebnis;
}
