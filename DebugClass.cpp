#include "DebugClass.h"

#if defined(ESP8266)
#include <ESP8266WiFi.h>          //https://github.com/esp8266/Arduino
extern ESP8266WiFiClass WiFi;
#elif defined(ESP32)
#include <WiFi.h>
extern WiFiClass WiFi;
#else
#error Only for ESP8266 or ESP32
#endif

WiFiServer telnetServer(TELNET_PORT);
WiFiClient telnetClient;
DebugClass::DebugClass() {}

void DebugClass::begin(String hostName) {
  _hostName = hostName;
  telnetServer.begin();
  telnetServer.setNoDelay(true);
  _help.reserve(120);
  _command.reserve(5);
  _command = "";
  _vor.reserve(_hostName.length()+3);
  _vor="("+_hostName+") ";
  _com.reserve(_vor.length()+22);
  _com=_vor+"Kommando empfangen: ";
  setHelp();
}

void DebugClass::setHelp() {
  _help = "Debug from ";
  _help+=_hostName;
  _help+=" IP: ";
  _help+=WiFi.localIP().toString();
  _help+="\n\rKommandos (mit <ENTER> beenden): q = Quit h = Hilfe s = Speicher";
  if (_rebootEnabled) _help+=" r = Reboot";
  // Serial.println(_help.length());
  // Serial.println(_help);
}

void DebugClass::handle() {
char c;  
  // neuer Client?
  if (telnetServer.hasClient()) {
    telnetClient = telnetServer.accept();
    if (!telnetClient) return;
    Serial.print("Neuer Client: ");Serial.println(telnetClient.remoteIP());
    telnetClient.setNoDelay(true); 
#if defined(ESP8266)
    telnetClient.flush(); 
#elif defined(ESP32)
    telnetClient.clear(); 
#endif		
    sendHelp();
    // puffer leeren
    while(telnetClient.available()) {
      telnetClient.read();
    }
  }
  _isConnected = (telnetClient && telnetClient.connected());
  if (!_isConnected) return;
  while(telnetClient.available()) {
    c = telnetClient.read();
    if (c == '\n' || c == '\r') {
      if (_command.length() > 0) {
        processCommand();
      }
      _command = "";
    }
    else {
      if (c>31 && c<128) _command.concat(c); 
    }
  }  
}

bool DebugClass::isConnected() {
  return _isConnected;  
}

void DebugClass::processCommand() {
  telnetClient.print(_com);telnetClient.println(_command);
  // Hilfe
  if (_command == "h") {
    sendHelp();
  }
  // Quit
  else if (_command == "q") {
    telnetClient.print(_vor);
    telnetClient.println("* Closing telnet connection ...");
    delay(5);
    telnetClient.stop();
    _isConnected = false;
  }
  // Speicher
  else if (_command == "s") {
    telnetClient.print(_vor);
    telnetClient.print("* Free Heap RAM: ");
    telnetClient.println(ESP.getFreeHeap());
  }
  // Reboot
  else if (_rebootEnabled && _command == "r") {
    telnetClient.print(_vor);
    telnetClient.println("* Resetting the ESP8266 ...");
    telnetClient.stop();
    telnetServer.stop();
    delay (500);
    // Reset
    ESP.restart();
  }
}

void DebugClass::sendHelp() {
  telnetClient.println(_help);
}

void DebugClass::setRebootEnabled(bool b) {
  _rebootEnabled = b;
  setHelp();
}
bool DebugClass::getRebootEnabled() {
  return _rebootEnabled;
}

size_t DebugClass::write(uint8_t c) {  
  constexpr byte anzahl {81};  // Länge Sendepuffer
  static char puffer[anzahl] {0};
	static byte idx {0};
	
  if (!_isConnected) return 0;
	puffer[idx++] = c;
	if (c==0xd || c==0xa || idx >= anzahl -1) {
	  for(byte i=0; i<idx; i++) telnetClient.write(puffer[i]);
		idx = 0;
	}
	return 1;
}

/* Einzelzeichen
size_t DebugClass::write(uint8_t c) {  
  if (!_isConnected) return 0;
	telnetClient.write(c);
	return 1;
}
*/

DebugClass Debug = DebugClass();
