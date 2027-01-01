// =========================================================================
// DYNAMISCHES CSS GENERIEREN (FARB-VARIABLEN EINFÜGEN)
// =========================================================================

// Lädt "/f.css" aus dem Flash und injiziert die gespeicherten Web-Farben als CSS-Variablen
String getDynamicCSS() {
  // Prüfen, ob die CSS-Vorlagendatei überhaupt im Dateisystem existiert
  if (!LittleFS.exists("/f.css")) {
    D1_Println("--> FEHLER: /f.css existiert nicht im LittleFS!");
    return "";                                       // Leeren String zurückgeben (führt zu HTTP 404)
  }

  File file = LittleFS.open("/f.css", "r");          // Datei im Lesemodus öffnen
  if (!file) return "";                              // Abbruch, falls Datei nicht geöffnet werden konnte
  String cssContent = file.readString();             // Gesamten Inhalt der CSS-Datei in den RAM laden
  file.close();                                      // Datei-Handle sofort wieder freigeben

  // Block mit CSS-Custom-Properties (Variablen) aus den globalen Farb-Strings aufbauen
  // (Doppelte Benennung auf Englisch/Deutsch sichert Kompatibilität mit allen HTML-Seiten)
  String cssVariables = "";
  cssVariables += "  --favcolor: "     + hintergrundFarbeW + ";\n"; // Hintergrundfarbe (engl. Alias)
  cssVariables += "  --favfarbe: "     + hintergrundFarbeW + ";\n"; // Hintergrundfarbe (dt. Alias)
  cssVariables += "  --favcolors: "    + schriftFarbeW     + ";\n"; // Text-/Schriftfarbe (engl. Alias)
  cssVariables += "  --schriftfarbe: " + schriftFarbeW     + ";\n"; // Text-/Schriftfarbe (dt. Alias)
  cssVariables += "  --buttoncolors: " + buttonFarbeW      + ";\n"; // Schaltflächenfarbe (engl. Alias)
  cssVariables += "  --buttonfarbe: "  + buttonFarbeW      + ";\n"; // Schaltflächenfarbe (dt. Alias)

  // Prüfen, ob der Platzhalter "{{global_vars}}" in der f.css vorhanden ist:
  if (cssContent.indexOf("{{global_vars}}") != -1) {
    cssContent.replace("{{global_vars}}", cssVariables); // Platzhalter gezielt durch Farb-Variablen ersetzen
  } else {
    // Fallback: Falls kein Platzhalter existiert, einen ":root"-Block ganz oben im CSS voranstellen
    cssContent = ":root {\n" + cssVariables + "}\n\n" + cssContent;
  }

  return cssContent;                                 // Fertiges, individuell eingefärbtes CSS zurückgeben
}

// =========================================================================
// HTTP-HANDLER FÜR STYLESHEET-AUSLIEFERUNG (/f.css)
// =========================================================================

// Wird aufgerufen, wenn der Browser "/f.css" anfordert
void handleCSS() {
  String currentCSS = getDynamicCSS();               // Aktuelles CSS mit den gespeicherten Farben erzeugen

  if (currentCSS != "") {
    // Browser-Caching deaktivieren, damit neu gewählte Farben sofort wirksam werden
    server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    server.send(200, "text/css", currentCSS);        // CSS mit korrektem MIME-Type "text/css" senden
  } else {
    // Fehlermeldung senden, falls /f.css fehlt oder leer ist
    server.send(404, "text/plain", "CSS konnte nicht geladen werden.");
  }
}

// =========================================================================
// REST-API ENDPOINT FÜR LIVE-FARBWERTE (/getLiveColors)
// =========================================================================

// Liefert die aktuell aktiven Hex-Farbcodes als JSON-Objekt an JavaScript-Clients
void handleGetLiveColors() {
  String json = "{";                                 // JSON-Objekt öffnen
  json += "\"bg\":\""   + hintergrundFarbeW + "\","; // Hintergrundfarbe unter Schlüssel "bg"
  json += "\"text\":\"" + schriftFarbeW     + "\","; // Schriftfarbe unter Schlüssel "text"
  json += "\"btn\":\""  + buttonFarbeW      + "\"";  // Buttonfarbe unter Schlüssel "btn"
  json += "}";                                       // JSON-Objekt schliessen

  server.send(200, "application/json", json);        // JSON-Antwort mit HTTP-Status 200 senden
}
