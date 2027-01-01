// #########################################################################
// DIGITALE WASSERWAAGE - MPU6050 VERSION (I2C GPIO 15 / 16)
// #########################################################################

void readMPU() {
  Wire.beginTransmission(mpuAddr);
  Wire.write(0x3B); // Startregister ACCEL_XOUT_H beim MPU6050
  if (Wire.endTransmission(false) != 0) return;

  if (Wire.requestFrom(mpuAddr, (uint8_t)6) == 6) {
    // MPU6050 liefert Big-Endian (High-Byte zuerst!)
    int16_t rawX = (int16_t)((Wire.read() << 8) | Wire.read());
    int16_t rawY = (int16_t)((Wire.read() << 8) | Wire.read());
    int16_t rawZ = (int16_t)((Wire.read() << 8) | Wire.read());

    // Bei +-4g Range ist 1g = 8192 LSB -> Umrechnung in m/s² (* 9.81f)
    float ax_ms2 = (rawX / 8192.0f) * 9.81f;
    float ay_ms2 = (rawY / 8192.0f) * 9.81f;
    float az_ms2 = (rawZ / 8192.0f) * 9.81f;

    if (isnan(ax_ms2) || abs(ax_ms2) > 20.0f || abs(az_ms2) > 20.0f) return;

    // Achsen-Zuordnung (falls dein Board flach oder hochkant montiert ist, hier ggf. Vorzeichen anpassen)
    x_filter = ax_ms2;   // Längsbeschleunigung in m/s² (Vorne/Hinten)
    y_filter = ay_ms2;   // Querbeschleunigung in m/s² (Links/Rechts)
    x = x_filter + x_corr;
    y = y_filter + y_corr;

    cm_Abweichung_VH = (int16_t)round(((float)radVH * x) / 98.1f);
    cm_Abweichung_LR = (int16_t)round(((float)radLR * y) / 98.1f);
    woKeilen();
  }
}

void getLevel() {
  // Misst jetzt sowohl wenn der Browser offen ist ALS AUCH wenn am Touch-Display die Wasserwaage angezeigt wird!
  if (millis() - lastMPUWebAccess < WEB_TIMEOUT || lv_scr_act() == ui_ScreenNIVELIERUNG) {
    readMPU();
    if (nivelKorrex(x, y, x_alt, y_alt)) {
      x_alt = x;
      y_alt = y;
    }
  }
}

bool nivelKorrex(float xn, float yn, float xa, float ya) {
  return (fabs(xn - xa) > KORREX || fabs(yn - ya) > KORREX);
}

void woKeilen() {
  if (x > KORREX * 2 && y > KORREX * 3)       keilenWo = "Hinten Links keilen";
  else if (x > KORREX * 2 && y < KORREX * -3) keilenWo = "Hinten Rechts keilen";
  else if (x < KORREX * -2 && y > KORREX * 3)  keilenWo = "Vorne Links keilen";
  else if (x < KORREX * -2 && y < KORREX * -3) keilenWo = "Vorne Rechts keilen";
  else if (x > KORREX * 2)                     keilenWo = "Hinten keilen";
  else if (x < KORREX * -2)                    keilenWo = "Vorne keilen";
  else if (y > KORREX * 3)                     keilenWo = "Links keilen";
  else if (y < KORREX * -3)                    keilenWo = "Rechts keilen";
  else                                         keilenWo = "Das Fahrzeug steht gerade";
}

void kalibriereWasserwaage() {
  D1_Println("MPU6050 Kalibrierung gestartet...");

  Wire.beginTransmission(mpuAddr);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(mpuAddr, (uint8_t)6) == 6) {
    int16_t rawX = (int16_t)((Wire.read() << 8) | Wire.read());
    int16_t rawY = (int16_t)((Wire.read() << 8) | Wire.read());
    int16_t rawZ = (int16_t)((Wire.read() << 8) | Wire.read());

    float ax_ms2 = (rawX / 8192.0f) * 9.81f;
    float ay_ms2 = (rawY / 8192.0f) * 9.81f;
    float az_ms2 = (rawZ / 8192.0f) * 9.81f;

    if (isnan(ax_ms2) || abs(ax_ms2) > 20.0f || abs(az_ms2) > 20.0f) return;

    x_filter = ax_ms2;
    y_filter = ay_ms2;
  } else {
    D1_Println("Fehler: MPU6050 konnte für Kalibrierung nicht ausgelesen werden!");
    return;
  }

  x_corr = -x_filter;
  y_corr = -y_filter;

  wasserWaageSave = 1;
  writeMemory();
  wasserWaageSave = 0;

  x_alt = 999.0f;
  y_alt = 999.0f;
}
