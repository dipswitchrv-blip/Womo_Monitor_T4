#pragma once
#include <Adafruit_ST7789.h>

class WomoTFT : public Adafruit_ST7789 {
  public:
    WomoTFT(int8_t cs, int8_t dc, int8_t rst) : Adafruit_ST7789(cs, dc, rst) {}
    void setOffset(uint8_t col, uint8_t row) {
      setColRowStart(col, row);
    }
};
