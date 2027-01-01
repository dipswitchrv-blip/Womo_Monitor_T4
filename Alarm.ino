// =========================================================================
// LUFTQUALITÄTS- & GAS-ALARM-ÜBERWACHUNG (CO2, CO, VOC/IAQ)
// =========================================================================

extern bool scd40Vorhanden;
extern uint16_t co2Ppm;
extern bool coAufheizPhaseAktiv;
extern float coPpm;
extern bool bme680Vorhanden;
extern int iaqIndex;
extern unsigned long timeoutloop;
extern uint8_t uiBrightness;

// Bestehende Alarm-Flags aus Womo_Monitor_T4.ino
extern bool gasAlarmAktiv;
extern bool gasAlarmQuittiert;

extern void setDisplayBrightness(uint8_t prozent);

// Globale Alarm-Variablen für Display_LVLG.ino & BLE
// Stufe: 0 = OK, 1 = Display-Hinweis (>=1200 CO2 10m), 2 = Voralarm (>=1700 CO2 10m), 3 = Vollalarm
volatile uint8_t luftAlarmStufe = 0;
String luftAlarmTitel = "";
String luftAlarmWert = "";

static unsigned long co2Over1200Since = 0;
static unsigned long co2Over1700Since = 0;
static unsigned long alarmMutedUntil = 0;
static uint8_t lastWokenLevel = 0;

void quittiereLuftAlarm() {
  gasAlarmQuittiert = true;
  alarmMutedUntil = millis() + 300000UL;  // 5 Minuten stumm
  D1_Println("[ALARM] Buzzer fuer 5 Minuten quittiert.");
}

void wakeDisplayForAlarm() {
  timeoutloop = millis();
  if (uiBrightness < 85) {
    setDisplayBrightness(240);
  }
}

void updateAirQualityAlarms() {
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck < 1000) return;
  lastCheck = millis();

  unsigned long now = millis();

  // Stummschaltung nach 5 Minuten wieder aufheben, falls Gefahr noch besteht
  if (gasAlarmQuittiert && now >= alarmMutedUntil) {
    gasAlarmQuittiert = false;
  }

  // 1. Timer für verzögerte CO2-Stufen (10 Minuten = 600.000 ms)
  if (scd40Vorhanden && co2Ppm >= 1200) {
    if (co2Over1200Since == 0) co2Over1200Since = now;
  } else {
    co2Over1200Since = 0;
  }

  if (scd40Vorhanden && co2Ppm >= 1700) {
    if (co2Over1700Since == 0) co2Over1700Since = now;
  } else {
    co2Over1700Since = 0;
  }

  // 2. Höchste aktive Alarmstufe ermitteln
  uint8_t newLevel = 0;
  String newTitle = "";
  String newValue = "";

  if (!coAufheizPhaseAktiv && coPpm >= 30.0f) {
    newLevel = 3;
    newTitle = "GEFAHR: KOHLENMONOXID (CO)!";
    newValue = "CO: " + String((int)roundf(coPpm)) + " PPM - SOFORT LUEFTEN!";
  } else if (scd40Vorhanden && co2Ppm >= 2000) {
    newLevel = 3;
    newTitle = "ALARM: CO2 KRITISCH HOCH!";
    newValue = "CO2: " + String(co2Ppm) + " PPM - LUEFTEN!";
  } else if (bme680Vorhanden && iaqIndex >= 150) {
    newLevel = 3;
    newTitle = "ALARM: LUFTQUALITAET (VOC)!";
    newValue = "VOC / IAQ: " + String(iaqIndex) + " - LUEFTEN!";
  } else if (co2Over1700Since > 0 && (now - co2Over1700Since >= 600000UL)) {
    newLevel = 2;
    newTitle = "WARNUNG: CO2 ERHOEHT";
    newValue = "CO2: " + String(co2Ppm) + " PPM (> 10 MIN)";
  } else if (co2Over1200Since > 0 && (now - co2Over1200Since >= 600000UL)) {
    newLevel = 1;
    newTitle = "HINWEIS: BITTE LUEFTEN";
    newValue = "CO2: " + String(co2Ppm) + " PPM (> 10 MIN)";
  }

  // Bei Eskalation auf Stufe 3 sofort wieder akustisch warnen, auch wenn vorher quittiert war
  if (newLevel == 3 && lastWokenLevel < 3) {
    gasAlarmQuittiert = false;
  }

  luftAlarmStufe = newLevel;
  luftAlarmTitel = newTitle;
  luftAlarmWert = newValue;
  gasAlarmAktiv = (newLevel == 3);

  // 3. Display aufwecken, sobald eine neue Alarmstufe erreicht wird
  if (newLevel > 0 && newLevel > lastWokenLevel) {
    wakeDisplayForAlarm();
  }
  if (newLevel == 0) {
    gasAlarmQuittiert = false;
  }
  lastWokenLevel = newLevel;
}
