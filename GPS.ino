
// =========================================================================
// GPS LIVE-ABFRAGE, ZEITBERECHNUNG & KOMPASS (SPEICHERSICHER)
// =========================================================================
// Registriert die Webserver-Route "/gps" für Live-Abfragen der GPS-Webseite
void gpsWeb() {
  server.on("/gps", []() {
    server.send(200, "application/json", readGPS());
  });
}

// Liest eingehende NMEA-Daten ohne String-Allokation aus Serial1 ein
// (Ideal für den schnellen Aufruf im loop(), ohne den Heap zu fragmentieren)
void updateGPS() {
  while (Serial1.available()) {
    gps.encode(Serial1.read());
  }

  // --- Basis-Positions- und Bewegungsdaten sicher übernehmen ---
  sat    = gps.satellites.value();
  muM    = gps.altitude.isValid() ? gps.altitude.meters() : 0;
  fSpeed = gps.speed.kmph();

  double rawCourse = gps.course.deg();
  if (gps.course.isValid() && !isnan(rawCourse) && rawCourse >= 0.0 && rawCourse <= 360.0) {
    courseDrive = rawCourse;
    const char* cardPtr = TinyGPSPlus::cardinal(courseDrive);
    heading = (cardPtr != nullptr) ? cardPtr : "* ";
  } else {
    courseDrive = 0.0;
    heading = "* ";
  }

  if (gps.location.isValid()) {
    longi = gps.location.lng();
    lati  = gps.location.lat();
  }

  // --- UTC-Datum und Uhrzeit übernehmen (inkl. Zeitzonen-Korrektur) ---
  if (gps.date.isValid() && gps.date.year() > 2024 && gps.time.isValid()) {
    tagR   = gps.date.day();
    monatR = gps.date.month();
    jahrR  = gps.date.year();
    minR   = gps.time.minute();
    secR   = gps.time.second();

    int korrigierteStunde = gps.time.hour() + zeitZone;
    if (korrigierteStunde >= 24) {
      stdR = korrigierteStunde - 24;
      tagR++;
      int tageImMonat = 31;
      if (monatR == 4 || monatR == 6 || monatR == 9 || monatR == 11) tageImMonat = 30;
      else if (monatR == 2) tageImMonat = ((jahrR % 4 == 0 && jahrR % 100 != 0) || (jahrR % 400 == 0)) ? 29 : 28;
      if (tagR > tageImMonat) {
        tagR = 1;
        monatR++;
        if (monatR > 12) {
          monatR = 1;
          jahrR++;
        }
      }
    } else if (korrigierteStunde < 0) {
      stdR = korrigierteStunde + 24;
      tagR--;
      if (tagR < 1) {
        monatR--;
        if (monatR < 1) {
          monatR = 12;
          jahrR--;
        }
        tagR = 31;
        if (monatR == 4 || monatR == 6 || monatR == 9 || monatR == 11) tagR = 30;
        else if (monatR == 2) tagR = ((jahrR % 4 == 0 && jahrR % 100 != 0) || (jahrR % 400 == 0)) ? 29 : 28;
      }
    } else {
      stdR = korrigierteStunde;
    }
    checkZero();
  }

  // --- Luftliniendistanz & Kompasskurs zum gespeicherten Heimatziel ---
  if (gps.location.isValid() && !isnan(lati) && !isnan(longi)) {
    double distMeters = TinyGPSPlus::distanceBetween(lati, longi, HOME_LAT, HOME_LON);
    distHome = (!isnan(distMeters) && distMeters >= 0.0) ? (uint16_t)(distMeters / 1000.0) : 0;

    double rawHomeCourse = TinyGPSPlus::courseTo(lati, longi, HOME_LAT, HOME_LON);
    if (!isnan(rawHomeCourse) && rawHomeCourse >= 0.0 && rawHomeCourse <= 360.0) {
      courseToHome = rawHomeCourse;
      const char* homeCardPtr = TinyGPSPlus::cardinal(courseToHome);
      courseHome = (homeCardPtr != nullptr) ? homeCardPtr : "* ";
    } else {
      courseToHome = 0.0;
      courseHome = "* ";
    }
  } else {
    distHome = 0;
    courseToHome = 0.0;
    courseHome = "* ";
  }

  // --- Kompass-Drehwinkel für die Grafik berechnen ---
  drehKompass = (int)round(courseDrive);
  int relHome = (int)round(courseToHome - courseDrive);
  if (relHome < 0) relHome += 360;
  drehKompasshome = relHome % 360;
}

// Baut den JSON-String nur dann zusammen, wenn Webserver oder Bluetooth ihn anfordern
String readGPS() {
  updateGPS();

  // Sicherstellen, dass dataTime sauber null-terminiert ist
  dataTime[sizeof(dataTime) - 1] = '\0';

  static char jsonBuf[300];
  snprintf(jsonBuf, sizeof(jsonBuf),
           "[\"%s\",%d,%.5f,%.5f,%d,\"%s\",%d,%d,%u,\"%s\",%.1f,%d,%d]",
           dataTime,
           (int)sat,
           isnan(lati) ? 0.0 : lati,
           isnan(longi) ? 0.0 : longi,
           (int)muM,
           heading.c_str(),
           (int)round(isnan(courseDrive) ? 0.0 : courseDrive),
           (int)fSpeed,
           (unsigned int)distHome,
           courseHome.c_str(),
           isnan(courseToHome) ? 0.0 : courseToHome,
           drehKompass,
           drehKompasshome
          );
  return String(jsonBuf);
}


// =========================================================================
// HILFSFUNKTION: EUROPÄISCHE SOMMERZEIT (MESZ) ERMITTELN
// =========================================================================

// Prüft anhand von Jahr, Monat, Tag und Stunde, ob europäische Sommerzeit gilt (true = Sommerzeit)
boolean summertime_EU(int year, byte month, byte day, byte hour) {
  if (month < 3 || month > 10) return false;         // Januar, Februar, November, Dezember -> immer Winterzeit
  if (month > 3 && month < 10) return true;          // April bis September -> immer Sommerzeit

  // Datum des letzten Sonntags im März und Oktober für das jeweilige Jahr berechnen
  int lastSundayMarch   = 31 - ((5 * year / 4 + 4) % 7); // Tag im März (25..31)
  int lastSundayOctober = 31 - ((5 * year / 4 + 1) % 7); // Tag im Oktober (25..31)

  // --- Sonderfall März (Beginn der Sommerzeit) ---
  if (month == 3) {
    if (day > lastSundayMarch) return true;          // Nach dem letzten Sonntag -> Sommerzeit
    if (day < lastSundayMarch) return false;         // Vor dem letzten Sonntag -> Winterzeit
    return (hour >= 1);                              // Am Umstellungstag ab 01:00 Uhr UTC -> Sommerzeit
  }

  // --- Sonderfall Oktober (Ende der Sommerzeit) ---
  if (month == 10) {
    if (day > lastSundayOctober) return false;       // Nach dem letzten Sonntag -> Winterzeit
    if (day < lastSundayOctober) return true;        // Vor dem letzten Sonntag -> Sommerzeit
    return (hour < 1);                               // Am Umstellungstag bis 01:00 Uhr UTC -> noch Sommerzeit
  }

  return false;                                      // Sicherheits-Fallback
}
