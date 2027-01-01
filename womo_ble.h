//##################################################################
//# App building
//# cd C:\Users\rolik\Desktop\RolandKaelin\Documents\Arduino\Womo_Monitor_T3\APP
//# npx cap sync android
//# npx cap open android
//##################################################################

#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>

#define WOMO_SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define WOMO_CHAR_RX_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define WOMO_CHAR_TX_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

static NimBLECharacteristic* pWomoTxChar = nullptr;
static bool womoBleConnected = false;

// Globale PIN- & Popup-Variablen für Display_LVLG.ino & BLETEST.ino
volatile uint32_t blePairingPin = 123456;
volatile bool bleShowPinPopup = false;

static volatile bool showPinPending = false;
static bool pinDrawn = false;
static volatile bool authDonePending = false;
static volatile bool authSuccess = false;

#define BLE_RX_BUF_SIZE 1024
static char bleRxBuffer[BLE_RX_BUF_SIZE];
static size_t bleRxLen = 0;
static portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
static unsigned long bleConnectMillis = 0;

extern String handleWomoApiRequest(const String& uri);
extern bool wlanAktiv;
extern bool adminZugriffErlaubt;
extern unsigned long timeoutloop;
extern bool bleVerbunden;
extern bool bleStatusGeaendert;
extern char blePeerText[24];

inline void setBlePeerLabel(const NimBLEAddress& addr) {
  String mac = String(addr.toString().c_str());
  mac.toUpperCase();

  if (mac == "AA:BB:CC:11:22:33") {
    snprintf(blePeerText, sizeof(blePeerText), "BLE: Roli");
  } else if (mac.length() >= 8) {
    snprintf(blePeerText, sizeof(blePeerText), "BLE %s", mac.substring(mac.length() - 8).c_str());
  } else {
    snprintf(blePeerText, sizeof(blePeerText), "BLE");
  }
}

class WomoBleServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
      (void)pServer;
      Serial.println("[BLE] Client verbunden.");
      womoBleConnected = true;
      bleVerbunden = true;
      snprintf(blePeerText, sizeof(blePeerText), "BLE");
      bleStatusGeaendert = true;
      authDonePending = false;

      bleConnectMillis = millis();
      if (!connInfo.isEncrypted() && !connInfo.isBonded()) {
        pinDrawn = false;
        showPinPending = true;
      } else {
        pinDrawn = false;
        showPinPending = false;
        bleShowPinPopup = false;
        if (connInfo.isBonded()) {
          setBlePeerLabel(connInfo.getIdAddress());
        }
      }

      NimBLEDevice::startSecurity(connInfo.getConnHandle());
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
      (void)pServer;
      (void)connInfo;
      Serial.printf("[BLE] Getrennt (Reason: %d) -> Starte Advertising neu...\r\n", reason);

      womoBleConnected = false;
      bleVerbunden = false;
      adminZugriffErlaubt = false;
      blePeerText[0] = '\0';
      bleStatusGeaendert = true;
      showPinPending = false;
      pinDrawn = false;
      bleShowPinPopup = false;
      authDonePending = false;

      // RX-Puffer sauber leeren
      portENTER_CRITICAL(&bleMux);
      bleRxLen = 0;
      bleRxBuffer[0] = '\0';
      portEXIT_CRITICAL(&bleMux);

      NimBLEDevice::startAdvertising();
    }

    void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
      showPinPending = false;
      pinDrawn = false;
      bleShowPinPopup = false;
      authSuccess = connInfo.isEncrypted();
      authDonePending = true;

      if (!connInfo.isEncrypted()) {
        bleVerbunden = false;
        adminZugriffErlaubt = false;
        blePeerText[0] = '\0';
        bleStatusGeaendert = true;
        NimBLEDevice::getServer()->disconnect(connInfo.getConnHandle());
        return;
      }

      setBlePeerLabel(connInfo.getIdAddress());
      bleStatusGeaendert = true;

      // Nächsten PIN erst nach abgeschlossener Kopplung neu würfeln
      blePairingPin = esp_random() % 900000UL + 100000UL;
      NimBLEDevice::setSecurityPasskey(blePairingPin);
    }
};

class WomoBleRxCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
      (void)connInfo;
      std::string val = pCharacteristic->getValue();
      size_t len = val.length();
      if (len == 0) return;

      portENTER_CRITICAL(&bleMux);
      if (bleRxLen + len + 1 < BLE_RX_BUF_SIZE) {
        memcpy(&bleRxBuffer[bleRxLen], val.data(), len);
        bleRxLen += len;
        bleRxBuffer[bleRxLen] = '\n';
        bleRxLen += 1;
        bleRxBuffer[bleRxLen] = '\0';
      }
      portEXIT_CRITICAL(&bleMux);
    }
};

inline void sendBleResponseChunked(const String& reqId, const String& payload) {
  if (!womoBleConnected || !pWomoTxChar) return;

  const size_t chunkSize = 420;
  size_t totalLen = payload.length();
  size_t totalChunks = (totalLen == 0) ? 1 : ((totalLen + chunkSize - 1) / chunkSize);

  for (size_t i = 0; i < totalChunks; i++) {
    size_t start = i * chunkSize;
    String part = payload.substring(start, min(start + chunkSize, totalLen));
    String packet = reqId + "|" + String(i + 1) + "/" + String(totalChunks) + "|" + part;
    pWomoTxChar->setValue((uint8_t*)packet.c_str(), packet.length());
    pWomoTxChar->notify();
    if (totalChunks > 1) delay(8);
  }
}

inline void setupWomoBLE(const char* deviceName = "WomoMonitor_S4") {
  NimBLEDevice::init(deviceName);
  NimBLEDevice::setMTU(512);

  blePairingPin = esp_random() % 900000UL + 100000UL;

  // Bonding = true, MITM (PIN) = true, Secure Connections = true
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  NimBLEDevice::setSecurityPasskey(blePairingPin);

  NimBLEServer* pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new WomoBleServerCallbacks());
  pServer->advertiseOnDisconnect(true);

  NimBLEService* pService = pServer->createService(WOMO_SERVICE_UUID);

  NimBLECharacteristic* pRxChar = pService->createCharacteristic(
                                    WOMO_CHAR_RX_UUID,
                                    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE_ENC
                                  );
  pRxChar->setCallbacks(new WomoBleRxCallbacks());

  pWomoTxChar = pService->createCharacteristic(
                  WOMO_CHAR_TX_UUID,
                  NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ_ENC
                );

  pService->start();

  NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData advData;
  advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  advData.setCompleteServices(NimBLEUUID(WOMO_SERVICE_UUID));
  pAdv->setAdvertisementData(advData);

  NimBLEAdvertisementData scanRespData;
  scanRespData.setName(deviceName);
  pAdv->setScanResponseData(scanRespData);

  pAdv->start();
}

inline void loopWomoBLE() {
  // Sicherheits-Watchdog: Falls kein Client mehr verbunden ist, Status & Advertising erzwingen
  static unsigned long lastBleWatch = 0;
  if (millis() - lastBleWatch >= 3000) {
    lastBleWatch = millis();
    NimBLEServer* pSrv = NimBLEDevice::getServer();
    if (pSrv && pSrv->getConnectedCount() == 0) {
      if (womoBleConnected || bleVerbunden) {
        Serial.println("[BLE] Watchdog: Verbindung beendet -> Setze Status zurueck.");
        womoBleConnected = false;
        bleVerbunden = false;
        adminZugriffErlaubt = false;
        blePeerText[0] = '\0';
        bleShowPinPopup = false;
        bleStatusGeaendert = true;
      }
      if (!NimBLEDevice::getAdvertising()->isAdvertising()) {
        NimBLEDevice::startAdvertising();
      }
    }
  }

  if (showPinPending && !pinDrawn && (millis() - bleConnectMillis > 150)) {
    pinDrawn = true;
    bleShowPinPopup = true;
    Serial.printf("[BLE] Pairing-PIN: %06lu\r\n", (unsigned long)blePairingPin);
  }

  if (authDonePending) {
    authDonePending = false;
    bleShowPinPopup = false;
    if (authSuccess) {
      timeoutloop = millis();
    }
  }

  static char localBatch[BLE_RX_BUF_SIZE];
  size_t copyLen = 0;

  portENTER_CRITICAL(&bleMux);
  if (bleRxLen > 0) {
    copyLen = bleRxLen;
    memcpy(localBatch, bleRxBuffer, copyLen + 1);
    bleRxLen = 0;
    bleRxBuffer[0] = '\0';
  }
  portEXIT_CRITICAL(&bleMux);

  if (copyLen == 0) return;

  String batch = String(localBatch);
  while (batch.length() > 0) {
    int nl = batch.indexOf('\n');
    String req = (nl >= 0) ? batch.substring(0, nl) : batch;
    batch = (nl >= 0) ? batch.substring(nl + 1) : "";
    req.trim();

    if (req.length() > 0) {
      int sep = req.indexOf('|');
      if (sep > 0) {
        String reqId = req.substring(0, sep);
        String uri = req.substring(sep + 1);
        String jsonResponse = handleWomoApiRequest(uri);
        sendBleResponseChunked(reqId, jsonResponse);
      }
    }
  }
}
