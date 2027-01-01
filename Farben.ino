// =========================================================================
// WEB-HANDLER FÜR FARBEINSTELLUNGEN (/farbenPage.html)
// =========================================================================

// Verarbeitet Farbänderungen aus dem Web-Formular und liefert anschliessend die Einstellungsseite aus
void handleFarbenPage() {
  bool farbeGeaendert = false;                       // Merker-Flag: wird auf true gesetzt, sobald mindestens eine Farbe neu ist

  // 1. Prüfen, ob eine neue Hintergrundfarbe ("favcolor") übergeben wurde
  if (server.hasArg("favcolor")) {
    hintergrundFarbeW = server.arg("favcolor");       // Neuen Hex-Farbcode (z. B. "#1a1a1a") in globale Variable übernehmen
    farbeGeaendert = true;                           // Änderung für späteres Speichern vormerken
  }

  // 2. Prüfen, ob eine neue Schriftfarbe ("favcolors") übergeben wurde
  if (server.hasArg("favcolors")) {
    schriftFarbeW = server.arg("favcolors");         // Neuen Hex-Farbcode in globale Variable übernehmen
    farbeGeaendert = true;                           // Änderung vormerken
  }

  // 3. Prüfen, ob eine neue Button-Farbe ("buttoncolors") übergeben wurde
  if (server.hasArg("buttoncolors")) {
    buttonFarbeW = server.arg("buttoncolors");       // Neuen Hex-Farbcode in globale Variable übernehmen
    farbeGeaendert = true;                           // Änderung vormerken
  }

  // =========================================================================
  // SPEICHERN IM NVS-FLASH (NUR BEI TATSÄCHLICHER ÄNDERUNG)
  // =========================================================================

  // Neue Farbwerte dauerhaft im nichtflüchtigen Speicher ablegen, damit sie nach Neustart erhalten bleiben
  if (farbeGeaendert) {
    writeMemory();                                   // Alle aktuellen Einstellungen inkl. Farben in "credentials" sichern
  }

  // =========================================================================
  // HTML-SEITE AUS DEM DATEISYSTEM STREAMEN
  // =========================================================================

  File file = LittleFS.open("/farbenPage.html", "r"); // HTML-Datei im Lesemodus aus dem LittleFS öffnen
  if (file) {
    server.streamFile(file, "text/html");            // Datei direkt und RAM-schonend an den Browser streamen
    file.close();                                    // Datei-Handle sauber schliessen
  } else {
    // Fehlermeldung senden, falls die HTML-Datei nicht ins LittleFS hochgeladen wurde
    server.send(404, "text/plain", "farbenPage.html fehlt im LittleFS!");
  }
}
