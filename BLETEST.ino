#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#define TEST_TFT_CS   12
#define TEST_TFT_DC   11
#define TEST_TFT_RST  9
#define TEST_TFT_MOSI 13
#define TEST_TFT_SCLK 10
#define TEST_TFT_BL   14

extern volatile uint32_t blePairingPin;
extern volatile bool bleShowPinPopup;


static Adafruit_ST7789 tftTest(TEST_TFT_CS, TEST_TFT_DC, TEST_TFT_MOSI, TEST_TFT_SCLK, TEST_TFT_RST);

void setupTestDisplayST7789() {
  pinMode(TEST_TFT_BL, OUTPUT);
  digitalWrite(TEST_TFT_BL, LOW); // LOW = Hintergrundbeleuchtung AN!

  tftTest.init(170, 320);
  tftTest.setRotation(1);
  tftTest.fillScreen(ST77XX_BLACK);
}

void updateTestDisplayST7789() {
  static int lastState = -1;
  static uint32_t lastPin = 0;

  int state = bleShowPinPopup ? 1 : (bleVerbunden ? 2 : 0);
  if (state == lastState && (state != 1 || blePairingPin == lastPin)) return;
  lastState = state;
  lastPin = blePairingPin;

  tftTest.fillScreen(ST77XX_BLACK);
  //tftTest.setFont(NULL);

  if (state == 1) {
    tftTest.setTextColor(ST77XX_YELLOW);
    tftTest.setTextSize(2);
    tftTest.setCursor(76, 18);
    tftTest.print("Bluetooth PIN");

    char pinBuf[16];
    snprintf(pinBuf, sizeof(pinBuf), "%03lu %03lu",
             (unsigned long)((blePairingPin / 1000) % 1000),
             (unsigned long)(blePairingPin % 1000));

    tftTest.setTextColor(ST77XX_WHITE);
    tftTest.setTextSize(5);
    tftTest.setCursor(55, 68);
    tftTest.print(pinBuf);

    tftTest.setTextColor(ST77XX_CYAN);
    tftTest.setTextSize(2);
    tftTest.setCursor(34, 134);
    tftTest.print("Code am Handy eingeben");
  }
  else if (state == 2) {
    tftTest.setTextColor(ST77XX_GREEN);
    tftTest.setTextSize(3);
    tftTest.setCursor(44, 74);
    tftTest.print("BLE VERBUNDEN");
  }
  else {
    tftTest.setTextColor(ST77XX_YELLOW);
    tftTest.setTextSize(2);
    tftTest.setCursor(64, 76);
    tftTest.print("Warte auf App...");
  }
}
