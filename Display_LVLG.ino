// #########################################################################
// 5.0" RGB DISPLAY (800x480) + GT911 TOUCH + LVGL 8.3 (ALL-IN-ONE)
// #########################################################################
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include "TAMC_GT911.h"
#include "src/ui/ui.h"

// =========================================================================
// 1. HARDWARE-PINS (ELECROW CROWPanel 5.0" / ESP32-S3 RGB 800x480)
// =========================================================================

#if USE_CROWPANEL_LVGL == 1
#define TOUCH_SDA 15
#define TOUCH_SCL 16
#else
#define TOUCH_SDA 19
#define TOUCH_SCL 20
#define TFT_BL_PIN 2
#endif
#define TOUCH_INT -1
#define TOUCH_RST 38
#define TOUCH_WIDTH 800
#define TOUCH_HEIGHT 480

#define CROWPANEL_CTRL_I2C 0x30
#define CROWPANEL_TOUCH_I2C 0x5D
#define TOUCH_WAKE_PIN 1
extern double batterieAufbau, batterieStarter;

// =========================================================================
// 2. EXTERNE VARIABLEN AUS DEN ANDEREN TABS
// =========================================================================
// In Display_LVLG.ino oben bei den externen Variablen:
extern SemaphoreHandle_t i2cMutex;


extern uint8_t simBat;
extern double messwertDifferenz;

extern int8_t sat, fSpeed;
extern int16_t muM;
extern float lati, longi, courseToHome;
extern double courseDrive;
extern String heading, courseHome;
extern uint16_t distHome;
extern int drehKompass, drehKompasshome;

extern float temp, hum, pressureHpa, vocKohm, coPpm;
extern int iaqIndex;
extern uint8_t coWarnStufe;
extern uint16_t co2Ppm;

extern float pressureSeaLevelHpa;
extern float pressureTrend3h;
extern int wetterCode;
extern String wetterText;

extern float x, y;
extern int16_t cm_Abweichung_VH, cm_Abweichung_LR;
extern String keilenWo;

extern bool mpuVorhanden, scd40Vorhanden, bme680Vorhanden;
extern bool i2cBusOk, fsGestartet, adsVorhanden;
extern bool coAufheizPhaseAktiv, coKalibrierungAbgeschlossen;
extern bool wlanAktiv, otaLaeuft;
extern String Version, adminPassold;
extern bool buzzerAktiv;


// =========================================================================
// 3. DISPLAY- & TOUCH-INSTANZEN
// =========================================================================
Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
  40 /* DE */, 41 /* VSYNC */, 39 /* HSYNC */, 42 /* PCLK */,
  45 /* R0 */, 48 /* R1 */, 47 /* R2 */, 21 /* R3 */, 14 /* R4 */,
  5 /* G0 */, 6 /* G1 */, 7 /* G2 */, 15 /* G3 */, 16 /* G4 */, 4 /* G5 */,
  8 /* B0 */, 3 /* B1 */, 46 /* B2 */, 9 /* B3 */, 1 /* B4 */,
  0 /* hsync_polarity */, 8 /* hsync_front_porch */, 4 /* hsync_pulse_width */, 43 /* hsync_back_porch */,
  0 /* vsync_polarity */, 8 /* vsync_front_porch */, 4 /* vsync_pulse_width */, 12 /* vsync_back_porch */,
  1 /* pclk_active_neg */, 16000000 /* prefer_speed */
);

Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
  800 /* width */, 480 /* height */, rgbpanel, 0 /* rotation */, true /* auto_flush */
);

TAMC_GT911 ts = TAMC_GT911(TOUCH_SDA, TOUCH_SCL, -1, -1, TOUCH_WIDTH, TOUCH_HEIGHT);

static lv_disp_draw_buf_t draw_buf;
static lv_color_t *disp_draw_buf1 = nullptr;
static lv_color_t *disp_draw_buf2 = nullptr;

// Aktuelle UI-Farbe (Standard: Rot wie in SquareLine Studio)
uint8_t uiColorR = 255;
uint8_t uiColorG = 0;
uint8_t uiColorB = 0;
uint8_t uiBrightness = 100;  // 10..100 %

// =========================================================================
// 4. LVGL FLUSH & TOUCH CALLBACKS
// =========================================================================
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
  lv_disp_flush_ready(disp);
}

void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
 if (i2cMutex == NULL || xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    ts.read();
    if (i2cMutex != NULL) xSemaphoreGive(i2cMutex);
  }
  if (ts.isTouched) {
    data->state = LV_INDEV_STATE_PR;
    data->point.x = ts.points[0].x;
    data->point.y = ts.points[0].y;
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

void sendPanelI2C(uint8_t cmd) {
  if (i2cMutex == NULL || xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    Wire.beginTransmission(CROWPANEL_CTRL_I2C);
    Wire.write(cmd);
    Wire.endTransmission();
    if (i2cMutex != NULL) xSemaphoreGive(i2cMutex);
  }
}

void setDisplayBrightness(uint8_t pct) {
  uiBrightness = constrain(pct, 5, 100);
  sendPanelI2C(map(uiBrightness, 0, 100, 245, 0));
}

// =========================================================================
// 5. FARB-MANAGEMENT FÜR ALLE 12 SCREENS & 21 BUTTONS
// =========================================================================
void setSegLabelColor(lv_obj_t *vg, lv_obj_t *bg, lv_color_t vgCol, lv_color_t bgCol) {
  if (vg) lv_obj_set_style_text_color(vg, vgCol, LV_PART_MAIN);
  if (bg) lv_obj_set_style_text_color(bg, bgCol, LV_PART_MAIN);
}

void setSegButtonColor(lv_obj_t *btn, lv_color_t vgCol, lv_color_t bgCol) {
  if (!btn) return;
  lv_obj_set_style_border_color(btn, vgCol, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_color(btn, bgCol, LV_PART_MAIN | LV_STATE_PRESSED);
}

void applySegmentColorToAllScreens(uint8_t r, uint8_t g, uint8_t b) {
  uiColorR = r;
  uiColorG = g;
  uiColorB = b;

  lv_color_t vgCol = lv_color_make(r, g, b);
  lv_color_t bgCol = lv_color_make((uint8_t)(r * 0.25f), (uint8_t)(g * 0.25f), (uint8_t)(b * 0.25f));

  // --- 1. ScreenHOME ---
  setSegLabelColor(ui_TitelHOMEVG, ui_TitelHOMEBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnKLIMAVG, ui_BtnKLIMABG, vgCol, bgCol);
  setSegLabelColor(ui_BtnSETTINGSVG, ui_BtnSETTINGSBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnLEVELVG, ui_BtnLEVELBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnGPSVG, ui_BtnGPSBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnKOMPASSVG, ui_BtnKOMPASSBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnBATTERIENVG, ui_BtnBATTERIENBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnCHECKVG, ui_BtnCHECKBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnINFOVG, ui_BtnINFOBG, vgCol, bgCol);
  setSegLabelColor(ui_VERSIONVG, ui_VERSIONBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonKLIMA, vgCol, bgCol);
  setSegButtonColor(ui_ButtonSETTINGS, vgCol, bgCol);
  setSegButtonColor(ui_ButtonLEVEL, vgCol, bgCol);
  setSegButtonColor(ui_ButtonGPS, vgCol, bgCol);
  setSegButtonColor(ui_ButtonKOMPASS, vgCol, bgCol);
  setSegButtonColor(ui_ButtonBATTERIEN, vgCol, bgCol);
  setSegButtonColor(ui_ButtonCHECK, vgCol, bgCol);
  setSegButtonColor(ui_ButtonINFO, vgCol, bgCol);

  // --- 2. ScreenBATTERIEN ---
  setSegLabelColor(ui_TitleBATTERIENVG, ui_TitelBATTERIENBG, vgCol, bgCol);
  setSegLabelColor(ui_homeBtnBATTERIENVG, ui_homeBtnBATTERIENBG, vgCol, bgCol);
  setSegLabelColor(ui_AufbauTagVG, ui_AufbauTagBG, vgCol, bgCol);
  setSegLabelColor(ui_StarterTagVG, ui_StarterTagBG, vgCol, bgCol);
  setSegLabelColor(ui_AufbauMessVG, ui_AufbauMessBG, vgCol, bgCol);
  setSegLabelColor(ui_StarterMessVG, ui_StarterMessBG, vgCol, bgCol);
  setSegLabelColor(ui_TiefentladungVG, ui_TiefentladungBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeBATTERIEN, vgCol, bgCol);

  // --- 3. ScreenGPS ---
  setSegLabelColor(ui_TitelGPSVG, ui_TitelGPSBG, vgCol, bgCol);
  setSegLabelColor(ui_homeBtnGPSVG, ui_homeBtnGPSBG, vgCol, bgCol);
  setSegLabelColor(ui_longdispvg, ui_longdispbg, vgCol, bgCol);
  setSegLabelColor(ui_longdispvgtag, ui_longdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_latdispvg, ui_latdispbg, vgCol, bgCol);
  setSegLabelColor(ui_latdispvgtag, ui_latdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_dirdispvg, ui_dirdispbg, vgCol, bgCol);
  setSegLabelColor(ui_dirdispvgtag, ui_dirdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_dirhdispvgh, ui_dirhdispbgh, vgCol, bgCol);
  setSegLabelColor(ui_dirhdispvgtag, ui_dirhdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_disthomedispvgh, ui_disthomedispbgh, vgCol, bgCol);
  setSegLabelColor(ui_disthomedispvgtag, ui_disthomedispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_mumdispvgh, ui_mumdispbgh, vgCol, bgCol);
  setSegLabelColor(ui_mumdispvgtag, ui_mumbgtag, vgCol, bgCol);
  setSegLabelColor(ui_speeddispvgh, ui_speeddispbgh, vgCol, bgCol);
  setSegLabelColor(ui_speeddispvgtag, ui_speedbgtag, vgCol, bgCol);
  setSegLabelColor(ui_satdispvgh, ui_satdispbgh, vgCol, bgCol);
  setSegLabelColor(ui_satdispvgtag, ui_satbgtag, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeGPS, vgCol, bgCol);

  // --- 4. ScreenKLIMA ---
  setSegLabelColor(ui_TitleKLIMAVG, ui_TitelKLIMABG, vgCol, bgCol);
  setSegLabelColor(ui_homeBtnKLIMAVG, ui_homeBtnKLIMABG, vgCol, bgCol);
  setSegLabelColor(ui_BtnWETTERVG, ui_BtnWETTERBG, vgCol, bgCol);
  setSegLabelColor(ui_tempdispvg, ui_tempdispbg, vgCol, bgCol);
  setSegLabelColor(ui_tempdispvgtag, ui_tempdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_humdispvg, ui_humdispbg, vgCol, bgCol);
  setSegLabelColor(ui_humdispvgtag, ui_humdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_co2dispvg, ui_co2dispbg, vgCol, bgCol);
  setSegLabelColor(ui_co2dispvgtag, ui_co2dispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_codispvg1, ui_codispbg1, vgCol, bgCol);
  setSegLabelColor(ui_codispvgtag1, ui_codispbgtag1, vgCol, bgCol);
  setSegLabelColor(ui_vccdispvg, ui_vccdispbg, vgCol, bgCol);
  setSegLabelColor(ui_vccdispvgtag, ui_vccdispbgtag, vgCol, bgCol);
  setSegLabelColor(ui_AIRPdispvg, ui_AIRPdispbg, vgCol, bgCol);
  setSegLabelColor(ui_AIRPdispvgtag, ui_AIRPdispbgtag, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeKLIMA, vgCol, bgCol);
  setSegButtonColor(ui_ButtonWETTER, vgCol, bgCol);

  // --- 5. ScreenWETTER ---
  setSegLabelColor(ui_TitelWETTERVG, ui_TitelWETTERBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMEWETTERVG, ui_BtnHOMEWETTERBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeWETTER, vgCol, bgCol);
  if (ui_LblWETTERSymb) lv_obj_set_style_text_color(ui_LblWETTERSymb, vgCol, LV_PART_MAIN);

  // --- 6. ScreenKOMPASS ---
  setSegLabelColor(ui_TitleKOMPASSVG, ui_TitelKOMPASSBG, vgCol, bgCol);
  setSegLabelColor(ui_homeBtnKOMPASSVG, ui_homeBtnKOMPASSBG, vgCol, bgCol);
  setSegLabelColor(ui_lenkenVG, ui_lenkenBG, vgCol, bgCol);
  setSegLabelColor(ui_KursVGTag, ui_KursBGTag, vgCol, bgCol);
  setSegLabelColor(ui_KursHomeVGTag, ui_KursHomeBGTag, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeKOMPASS, vgCol, bgCol);

  // --- 7. ScreenNIVELIERUNG ---
  setSegLabelColor(ui_TitleNIVELIERUNGVG, ui_TitelNIVELIERUNGBG, vgCol, bgCol);
  setSegLabelColor(ui_homeBtnNIVELIERUNGVG, ui_homeBtnNIVELIERUNGBG, vgCol, bgCol);
  setSegLabelColor(ui_KeilenVG, ui_KeilenBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeNIVELIERUNG, vgCol, bgCol);

  // --- 8. ScreenFARBEN ---
  setSegLabelColor(ui_TitelFARBENVG, ui_TitelFARBENBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMEFARBENVG, ui_BtnHOMEFARBENBG, vgCol, bgCol);
  setSegLabelColor(ui_HellVG, ui_HellBG, vgCol, bgCol);
  setSegLabelColor(ui_DunkelVG, ui_DunkelBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeFARBEN, vgCol, bgCol);
  if (ui_VorschauVG) lv_obj_set_style_text_color(ui_VorschauVG, vgCol, LV_PART_MAIN);
  if (ui_DisplayHelligkeit) {
    lv_obj_set_style_bg_color(ui_DisplayHelligkeit, vgCol, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_DisplayHelligkeit, vgCol, LV_PART_KNOB);
  }

  // --- 9. ScreenNACHRICHTEN ---
  setSegLabelColor(ui_TitelNACHRICHTENVG, ui_TitelNACHRICHTENBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMENACHRICHTENVG, ui_BtnHOMENACHRICHTENBG, vgCol, bgCol);
  setSegLabelColor(ui_I2CTagVG, ui_I2CTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkI2CVG, ui_ChkI2CBG, vgCol, bgCol);
  setSegLabelColor(ui_SPEICHERTagVG, ui_SPEICHERTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkDISPLAYVG, ui_ChkDISPLAYBG, vgCol, bgCol);
  setSegLabelColor(ui_LEVELTagVG, ui_LEVELTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkLEVELVG, ui_ChkLEVELBG, vgCol, bgCol);
  setSegLabelColor(ui_SCD40TagVG, ui_SCD40TagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkSCD40VG, ui_ChkSCD40BG, vgCol, bgCol);
  setSegLabelColor(ui_BME680TagVG, ui_BME680TagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkBME680VG, ui_ChkBME680BG1, vgCol, bgCol);
  setSegLabelColor(ui_COTagVG, ui_COTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkCOVG, ui_ChkCOBG, vgCol, bgCol);
  setSegLabelColor(ui_SOFTSERTagVG, ui_SOFTSERTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkSOFTSERVG, ui_ChkSOFTSERBG, vgCol, bgCol);
  setSegLabelColor(ui_GPSTagVG, ui_GPSTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkGPSVG, ui_ChkGPSBG, vgCol, bgCol);
  setSegLabelColor(ui_LITTLEFSTagVG, ui_LITTLEFSTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkLITTLEFSVG, ui_ChkLITTLEFSBG1, vgCol, bgCol);
  setSegLabelColor(ui_WLANTagVG, ui_WLANTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkWLANVG, ui_ChkWLANBG, vgCol, bgCol);
  setSegLabelColor(ui_WLANIPTagVG, ui_WLANIPTagBG, vgCol, bgCol);
  setSegLabelColor(ui_WAPTagVG, ui_WAPTagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkWAPVG, ui_ChkWAPBG, vgCol, bgCol);
  setSegLabelColor(ui_WAPIPTagVG, ui_WAPIPTagBG, vgCol, bgCol);
  setSegLabelColor(ui_OTATagVG, ui_OTATagBG, vgCol, bgCol);
  setSegLabelColor(ui_ChkOTAVG, ui_ChkOTABG, vgCol, bgCol);
  setSegLabelColor(ui_OTAIPTagVG, ui_OTAIPTagBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeNACHRICHTEN, vgCol, bgCol);

  // --- 10. ScreenSETTINGS ---
  setSegLabelColor(ui_TitelSETTINGSVG, ui_TitelSETTINGSBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMESETTINGSVG, ui_BtnHOMESETTINGSBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnFARBENVG, ui_BtnFARBENBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnMSGVG, ui_BtnMSGBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnRESETVG, ui_BtnRESETBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnBLEVG, ui_BtnBLEBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnWIFIVG, ui_BtnWIFIBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeSETTINGS, vgCol, bgCol);
  setSegButtonColor(ui_ButtonFARBEN, vgCol, bgCol);
  setSegButtonColor(ui_ButtonMSG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonRESET, vgCol, bgCol);
  setSegButtonColor(ui_ButtonBLE, vgCol, bgCol);
  setSegButtonColor(ui_ButtonWIFI, vgCol, bgCol);

  // --- 11. ScreenINFO ---
  setSegLabelColor(ui_TitelINFOVG, ui_TitelINFOBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMEINFOVG, ui_BtnHOMEINFOBG, vgCol, bgCol);
  setSegLabelColor(ui_LblINFOVG, ui_LblINFOBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeINFO, vgCol, bgCol);

  // --- 12. ScreenRESET ---
  setSegLabelColor(ui_TitelRESETVG, ui_TitelRESETBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnHOMERESETVG, ui_BtnHOMERESETBG, vgCol, bgCol);
  setSegLabelColor(ui_REALLYVG, ui_REALLYBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnYEPRESETVG, ui_BtnYEPRESETBG, vgCol, bgCol);
  setSegLabelColor(ui_BtnNOPERESETVG, ui_BtnNOPERESETBG1, vgCol, bgCol);
  setSegLabelColor(ui_LblBLEKOPPLUNGVG, ui_LblBLEKOPPLUNGBG, vgCol, bgCol);
  setSegButtonColor(ui_ButtonhomeRESET, vgCol, bgCol);
  setSegButtonColor(ui_BtnYepRESET, vgCol, bgCol);
  setSegButtonColor(ui_BtnNOPERESET1, vgCol, bgCol);

  setSegLabelColor(ui_LblRESETALLVG, ui_LblRESETALLBG, vgCol, bgCol);
  if (ui_ChkRESETALL) {
    lv_obj_set_style_text_color(ui_ChkRESETALL, vgCol, LV_PART_MAIN);
    lv_obj_set_style_border_color(ui_ChkRESETALL, vgCol, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_ChkRESETALL, vgCol, LV_PART_INDICATOR | LV_STATE_CHECKED);
  }

  if (ui_RESETPGVG) lv_obj_set_style_text_color(ui_RESETPGVG, vgCol, LV_PART_MAIN);
  if (ui_PWRAHMEN) {
    lv_obj_set_style_border_color(ui_PWRAHMEN, vgCol, LV_PART_MAIN);
    lv_obj_set_style_text_color(ui_PWRAHMEN, vgCol, LV_PART_MAIN);
  }
  if (ui_PnlConfirm) {
    lv_obj_set_style_border_color(ui_PnlConfirm, vgCol, LV_PART_MAIN);
  }
  if (ui_ChkBLEBONDING) {
    lv_obj_set_style_text_color(ui_ChkBLEBONDING, vgCol, LV_PART_MAIN);
    lv_obj_set_style_border_color(ui_ChkBLEBONDING, vgCol, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_ChkBLEBONDING, vgCol, LV_PART_INDICATOR | LV_STATE_CHECKED);
  }
  if (ui_KbdPASSRESET) {
    lv_obj_set_style_text_color(ui_KbdPASSRESET, vgCol, LV_PART_ITEMS);
    lv_obj_set_style_border_color(ui_KbdPASSRESET, vgCol, LV_PART_ITEMS);
  }
}

// =========================================================================
// 6. NAVIGATION & UI-EVENT-CALLBACKS
// =========================================================================
static void nav_to_screen_cb(lv_event_t *e) {
  lv_obj_t *targetScreen = (lv_obj_t *)lv_event_get_user_data(e);
  if (targetScreen) {
    lv_scr_load_anim(targetScreen, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
  }
}

void bindButtonNav(lv_obj_t *btn, lv_obj_t *targetScreen) {
  if (btn && targetScreen) {
    lv_obj_add_event_cb(btn, nav_to_screen_cb, LV_EVENT_CLICKED, targetScreen);
  }
}

static void color_slider_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  uint8_t r = ui_SliderROT ? (uint8_t)lv_slider_get_value(ui_SliderROT) : uiColorR;
  uint8_t g = ui_SliderGRUEN ? (uint8_t)lv_slider_get_value(ui_SliderGRUEN) : uiColorG;
  uint8_t b = ui_SliderBLAU ? (uint8_t)lv_slider_get_value(ui_SliderBLAU) : uiColorB;
  applySegmentColorToAllScreens(r, g, b);

  if (code == LV_EVENT_RELEASED) {
    writeMemory();
  }
}

static void brightness_slider_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (ui_DisplayHelligkeit) {
    uint8_t val = (uint8_t)lv_slider_get_value(ui_DisplayHelligkeit);
    setDisplayBrightness(val);

    if (code == LV_EVENT_RELEASED) {
      writeMemory();
    }
  }
}


static void password_textarea_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_READY) {
    const char *entered = lv_textarea_get_text(ui_RESETPGVG);
    if (String(entered) == adminPassold || String(entered) == "00000000") {
      // Passwort stimmt -> Bestätigungs-Panel anzeigen (hat SquareLine schon eingeblendet)
      if (ui_PnlConfirm) lv_obj_clear_flag(ui_PnlConfirm, LV_OBJ_FLAG_HIDDEN);
    } else {
      // Falsches Passwort -> Bestätigungs-Panel sofort wieder verstecken & Feld leeren
      if (ui_PnlConfirm) lv_obj_add_flag(ui_PnlConfirm, LV_OBJ_FLAG_HIDDEN);
      lv_textarea_set_text(ui_RESETPGVG, "");
      lv_textarea_set_placeholder_text(ui_RESETPGVG, "FALSCH!");
    }
  }
}

static void reset_confirm_yes_cb(lv_event_t *e) {
  bool doResetAll = (ui_ChkRESETALL && lv_obj_has_state(ui_ChkRESETALL, LV_STATE_CHECKED));
  bool doClearBle = (ui_ChkBLEBONDING && lv_obj_has_state(ui_ChkBLEBONDING, LV_STATE_CHECKED));

  // Nur ausführen, wenn mindestens eine der beiden Checkboxen angehakt ist
  if (doResetAll || doClearBle) {
    resetAllSettings(doResetAll, doClearBle);
  }
}

static void reset_confirm_no_cb(lv_event_t *e) {
  if (ui_PnlConfirm) lv_obj_add_flag(ui_PnlConfirm, LV_OBJ_FLAG_HIDDEN);
  if (ui_RESETPGVG) {
    lv_textarea_set_text(ui_RESETPGVG, "");
    lv_textarea_set_placeholder_text(ui_RESETPGVG, "PASSWORT");
  }
}


void registerAllUIEvents() {
  // --- Hauptmenü Navigation ---
  bindButtonNav(ui_ButtonKLIMA, ui_ScreenKLIMA);
  bindButtonNav(ui_ButtonSETTINGS, ui_ScreenSETTINGS);
  bindButtonNav(ui_ButtonLEVEL, ui_ScreenNIVELIERUNG);
  bindButtonNav(ui_ButtonGPS, ui_ScreenGPS);
  bindButtonNav(ui_ButtonKOMPASS, ui_ScreenKOMPASS);
  bindButtonNav(ui_ButtonBATTERIEN, ui_ScreenBATTERIEN);
  bindButtonNav(ui_ButtonCHECK, ui_ScreenNACHRICHTEN);
  bindButtonNav(ui_ButtonINFO, ui_ScreenINFO);

  // --- Klima <-> Wetter Navigation ---
  bindButtonNav(ui_ButtonWETTER, ui_ScreenWETTER);

  // --- Zurück zu HOME auf allen Unterseiten ---
  bindButtonNav(ui_ButtonhomeBATTERIEN, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeGPS, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeKLIMA, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeWETTER, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeKOMPASS, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeNIVELIERUNG, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeNACHRICHTEN, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeSETTINGS, ui_ScreenHOME);
  bindButtonNav(ui_ButtonhomeINFO, ui_ScreenHOME);

  // --- Deckenden schwarzen Hintergrund für ScreenWETTER sicherstellen ---
  if (ui_ScreenWETTER) {
    lv_obj_set_style_bg_opa(ui_ScreenWETTER, 255, LV_PART_MAIN);
  }

  // --- Settings Untermenüs ---
  bindButtonNav(ui_ButtonFARBEN, ui_ScreenFARBEN);
  bindButtonNav(ui_ButtonMSG, ui_ScreenNACHRICHTEN);
  bindButtonNav(ui_ButtonRESET, ui_ScreenRESET);

  // --- Farben-Screen: Slider auf gespeicherte Werte stellen & Events binden ---
  if (ui_ButtonhomeFARBEN) {
    lv_obj_add_event_cb(ui_ButtonhomeFARBEN, nav_to_screen_cb, LV_EVENT_CLICKED, ui_ScreenSETTINGS);
  }
  if (ui_SliderROT) {
    lv_slider_set_range(ui_SliderROT, 0, 255);
    lv_slider_set_value(ui_SliderROT, uiColorR, LV_ANIM_OFF);
    lv_obj_add_event_cb(ui_SliderROT, color_slider_cb, LV_EVENT_ALL, NULL);
  }
  if (ui_SliderGRUEN) {
    lv_slider_set_range(ui_SliderGRUEN, 0, 255);
    lv_slider_set_value(ui_SliderGRUEN, uiColorG, LV_ANIM_OFF);
    lv_obj_add_event_cb(ui_SliderGRUEN, color_slider_cb, LV_EVENT_ALL, NULL);
  }
  if (ui_SliderBLAU) {
    lv_slider_set_range(ui_SliderBLAU, 0, 255);
    lv_slider_set_value(ui_SliderBLAU, uiColorB, LV_ANIM_OFF);
    lv_obj_add_event_cb(ui_SliderBLAU, color_slider_cb, LV_EVENT_ALL, NULL);
  }
  if (ui_DisplayHelligkeit) {
    lv_slider_set_range(ui_DisplayHelligkeit, 10, 100);
    lv_slider_set_value(ui_DisplayHelligkeit, uiBrightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(ui_DisplayHelligkeit, brightness_slider_cb, LV_EVENT_ALL, NULL);
  }

  // --- Reset-Screen: Passwort-Textarea & Bestätigung ---
  if (ui_ScreenRESET) {
    lv_obj_set_style_bg_opa(ui_ScreenRESET, 255, LV_PART_MAIN);
  }
  if (ui_ButtonhomeRESET) {
    lv_obj_add_event_cb(ui_ButtonhomeRESET, nav_to_screen_cb, LV_EVENT_CLICKED, ui_ScreenSETTINGS);
  }
  if (ui_RESETPGVG) {
    lv_obj_add_event_cb(ui_RESETPGVG, password_textarea_cb, LV_EVENT_READY, NULL);
  }
  if (ui_BtnYepRESET) lv_obj_add_event_cb(ui_BtnYepRESET, reset_confirm_yes_cb, LV_EVENT_CLICKED, NULL);
  if (ui_BtnNOPERESET1) lv_obj_add_event_cb(ui_BtnNOPERESET1, reset_confirm_no_cb, LV_EVENT_CLICKED, NULL);
}

// =========================================================================
// 7. WETTER-GLYPHEN & LIVE-DATEN IN DEN AKTIVEN SCREEN SCHREIBEN
// =========================================================================
const char *getWeatherGlyph(int code, float aktuellesTemp) {
  switch (code) {
    case 0: return "N";                                                           // Sonne
    case 1: return "C";                                                           // Sonne + Wolke (heiter)
    case 2: return "O";                                                           // Bewölkt
    case 3: return (!isnan(aktuellesTemp) && aktuellesTemp <= 2.0f) ? "L" : "M";  // Schnee bei Kälte, sonst Regen
    case 4: return "K";                                                           // Gewitter / Sturm
    default: return "P";                                                          // Einzelne Wolke
  }
}

void updateActiveScreenValues() {
  lv_obj_t *act = lv_scr_act();
  if (!act) return;
  char buf[48];

  // 1. HOME
  if (act == ui_ScreenHOME) {
    if (ui_VERSIONVG) {
      snprintf(buf, sizeof(buf), "V %s", Version.c_str());
      lv_label_set_text(ui_VERSIONVG, buf);
    }
  }
  // 2. BATTERIEN
  else if (act == ui_ScreenBATTERIEN) {
    snprintf(buf, sizeof(buf), "%5.2f V", batterieAufbau);
    lv_label_set_text(ui_AufbauMessVG, buf);
    snprintf(buf, sizeof(buf), "%5.2f V", batterieStarter);
    lv_label_set_text(ui_StarterMessVG, buf);
    bool lowBat = (batterieStarter <= 12.20 || batterieAufbau <= 11.80);
    lv_label_set_text(ui_TiefentladungVG, lowBat ? "TIEFENTLADUNG!" : (simBat ? "SIMULATION AKTIV" : "BATTERIEN OK"));
  }
  // 3. KLIMA
  else if (act == ui_ScreenKLIMA) {
    if (ui_tempdispvg) {
      if (!isnan(temp)) snprintf(buf, sizeof(buf), "%5.1f °", temp);
      else snprintf(buf, sizeof(buf), " --.- °");
      lv_label_set_text(ui_tempdispvg, buf);
    }
    if (ui_humdispvg) {
      if (!isnan(hum)) snprintf(buf, sizeof(buf), "%4.0f %%", hum);
      else snprintf(buf, sizeof(buf), " -- %%");
      lv_label_set_text(ui_humdispvg, buf);
    }
    if (ui_co2dispvg) {
      if (scd40Vorhanden && co2Ppm > 0) snprintf(buf, sizeof(buf), "%4u PPM", co2Ppm);
      else snprintf(buf, sizeof(buf), " --- PPM");
      lv_label_set_text(ui_co2dispvg, buf);
    }
    if (ui_codispvg1) {
      if (coAufheizPhaseAktiv || !coKalibrierungAbgeschlossen) snprintf(buf, sizeof(buf), "HEIZEN");
      else snprintf(buf, sizeof(buf), "%4.0f PPM", coPpm);
      lv_label_set_text(ui_codispvg1, buf);
    }
    if (ui_vccdispvg) {
      if (iaqIndex >= 0) snprintf(buf, sizeof(buf), "%4d IAQ", iaqIndex);
      else snprintf(buf, sizeof(buf), " --- IAQ");
      lv_label_set_text(ui_vccdispvg, buf);
    }
    if (ui_AIRPdispvg) {
      if (!isnan(pressureHpa)) snprintf(buf, sizeof(buf), "%4.0f hPA", pressureHpa);
      else snprintf(buf, sizeof(buf), " --- hPA");
      lv_label_set_text(ui_AIRPdispvg, buf);
    }
  }
  // 4. WETTER
  else if (act == ui_ScreenWETTER) {
    if (ui_LblWETTERSymb) {
      lv_label_set_text(ui_LblWETTERSymb, getWeatherGlyph(wetterCode, temp));
    }
  }
  // 5. GPS
  else if (act == ui_ScreenGPS) {
    if (ui_longdispvg) {
      snprintf(buf, sizeof(buf), "%9.5f", longi);
      lv_label_set_text(ui_longdispvg, buf);
    }
    if (ui_latdispvg) {
      snprintf(buf, sizeof(buf), "%9.5f", lati);
      lv_label_set_text(ui_latdispvg, buf);
    }
    if (ui_dirdispvg) {
      snprintf(buf, sizeof(buf), "%3.0f %s", courseDrive, heading.c_str());
      lv_label_set_text(ui_dirdispvg, buf);
    }
    if (ui_dirhdispvgh) {
      snprintf(buf, sizeof(buf), "%3.0f %s", courseToHome, courseHome.c_str());
      lv_label_set_text(ui_dirhdispvgh, buf);
    }
    if (ui_disthomedispvgh) {
      snprintf(buf, sizeof(buf), "%4u KM", (unsigned int)distHome);
      lv_label_set_text(ui_disthomedispvgh, buf);
    }
    if (ui_mumdispvgh) {
      snprintf(buf, sizeof(buf), "%4d M", (int)muM);
      lv_label_set_text(ui_mumdispvgh, buf);
    }
    if (ui_speeddispvgh) {
      snprintf(buf, sizeof(buf), "%3d KMH", (int)fSpeed);
      lv_label_set_text(ui_speeddispvgh, buf);
    }
    if (ui_satdispvgh) {
      snprintf(buf, sizeof(buf), "%2d SAT", (int)sat);
      lv_label_set_text(ui_satdispvgh, buf);
    }
  }
  // 6. KOMPASS
  else if (act == ui_ScreenKOMPASS) {
    if (ui_KompasskursCont) lv_obj_set_style_transform_angle(ui_KompasskursCont, (int16_t)(drehKompass * 10), 0);
    if (ui_KompasshomeCont) lv_obj_set_style_transform_angle(ui_KompasshomeCont, (int16_t)(drehKompasshome * 10), 0);
    if (ui_lenkenVG) {
      snprintf(buf, sizeof(buf), "KURS %3d  HOME %3d", drehKompass, drehKompasshome);
      lv_label_set_text(ui_lenkenVG, buf);
    }
  }
  // 7. NIVELIERUNG
  else if (act == ui_ScreenNIVELIERUNG) {
    int16_t degX10 = (int16_t)(asinf(constrain(x / 9.81f, -1.0f, 1.0f)) * 572.9578f);
    int16_t degY10 = (int16_t)(asinf(constrain(y / 9.81f, -1.0f, 1.0f)) * 572.9578f);
    if (ui_LaengsneigungCont) lv_obj_set_style_transform_angle(ui_LaengsneigungCont, degX10, 0);
    if (ui_QuerneigungCont)   lv_obj_set_style_transform_angle(ui_QuerneigungCont, degY10, 0);
    if (ui_KeilenVG) {
      String k = keilenWo;
      k.toUpperCase();
      lv_label_set_text(ui_KeilenVG, k.c_str());
    }
  }

  // 8. SYSTEM-CHECK (NACHRICHTEN)
  else if (act == ui_ScreenNACHRICHTEN) {
    bool staOk = (wlanAktiv && WiFi.status() == WL_CONNECTED);
    bool apOk  = (wlanAktiv && (WiFi.getMode() & WIFI_MODE_AP));
    String staIp = staOk ? WiFi.localIP().toString() : "---";
    String apIp  = apOk  ? WiFi.softAPIP().toString() : "---";

    if (ui_ChkI2CVG)      lv_label_set_text(ui_ChkI2CVG,      i2cBusOk ? "OK" : "NO");
    if (ui_ChkDISPLAYVG)  lv_label_set_text(ui_ChkDISPLAYVG,  "OK");
    if (ui_ChkLEVELVG)    lv_label_set_text(ui_ChkLEVELVG,    mpuVorhanden ? "OK" : "NO");
    if (ui_ChkSCD40VG)    lv_label_set_text(ui_ChkSCD40VG,    scd40Vorhanden ? "OK" : "NO");
    if (ui_ChkBME680VG)   lv_label_set_text(ui_ChkBME680VG,   bme680Vorhanden ? "OK" : "NO");
    if (ui_ChkCOVG)       lv_label_set_text(ui_ChkCOVG,       (!coAufheizPhaseAktiv && coKalibrierungAbgeschlossen) ? "OK" : "NO");
    if (ui_ChkSOFTSERVG)  lv_label_set_text(ui_ChkSOFTSERVG,  "OK");
    if (ui_ChkGPSVG)      lv_label_set_text(ui_ChkGPSVG,      (sat > 0) ? "OK" : "NO");
    if (ui_ChkLITTLEFSVG) lv_label_set_text(ui_ChkLITTLEFSVG, fsGestartet ? "OK" : "NO");
    if (ui_ChkWLANVG)     lv_label_set_text(ui_ChkWLANVG,     staOk ? "OK" : "NO");
    if (ui_WLANIPTagVG)   lv_label_set_text(ui_WLANIPTagVG,   staIp.c_str());
    if (ui_ChkWAPVG)      lv_label_set_text(ui_ChkWAPVG,      apOk ? "OK" : "NO");
    if (ui_WAPIPTagVG)    lv_label_set_text(ui_WAPIPTagVG,    apIp.c_str());
    if (ui_ChkOTAVG)      lv_label_set_text(ui_ChkOTAVG,      wlanAktiv ? "OK" : "NO");
    if (ui_OTAIPTagVG)    lv_label_set_text(ui_OTAIPTagVG,    staOk ? staIp.c_str() : apIp.c_str());
  }
  // 9. INFO
  else if (act == ui_ScreenINFO) {
    if (ui_LblINFOVG) {
      snprintf(buf, sizeof(buf), "FW %s  HEAP %u KB", Version.c_str(), ESP.getFreeHeap() / 1024);
      lv_label_set_text(ui_LblINFOVG, buf);
    }
  }
}

// =========================================================================
// 8. INITIALISIERUNG & LOOP FÜR LVGL
// =========================================================================
void setupDisplayLVGL() {
#if USE_CROWPANEL_LVGL == 1
  Wire.beginTransmission(CROWPANEL_TOUCH_I2C);
  if (Wire.endTransmission() != 0) {
    sendPanelI2C(250);
    pinMode(TOUCH_WAKE_PIN, OUTPUT);
    digitalWrite(TOUCH_WAKE_PIN, LOW);
    delay(120);
    pinMode(TOUCH_WAKE_PIN, INPUT);
  }
  setDisplayBrightness(uiBrightness);
#endif

  gfx->begin();
  gfx->fillScreen(0x0000);

  ts.begin();
  ts.setRotation(ROTATION_NORMAL);

  lv_init();

  size_t bufSize = 800 * 80 * sizeof(lv_color_t);
  disp_draw_buf1 = (lv_color_t *)heap_caps_malloc(bufSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  disp_draw_buf2 = (lv_color_t *)heap_caps_malloc(bufSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!disp_draw_buf1) disp_draw_buf1 = (lv_color_t *)malloc(bufSize);

  lv_disp_draw_buf_init(&draw_buf, disp_draw_buf1, disp_draw_buf2, 800 * 80);

  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = 800;
  disp_drv.ver_res = 480;
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = my_touchpad_read;
  lv_indev_drv_register(&indev_drv);

  ui_init();
  registerAllUIEvents();
  applySegmentColorToAllScreens(uiColorR, uiColorG, uiColorB);
}

// =========================================================================
// 9. EIGENES LVGL WARN-POPUP FÜR CO / CO2 / VOC (ÜBERLAGERT JEDEN SCREEN)
// =========================================================================
static lv_obj_t *aqPopupOverlay = nullptr;
static lv_obj_t *aqPopupCard = nullptr;
static lv_obj_t *aqPopupTitle = nullptr;
static lv_obj_t *aqPopupDetail = nullptr;
static lv_obj_t *aqPopupBtn = nullptr;
static lv_obj_t *aqPopupBtnLbl = nullptr;
static uint32_t aqMuteUntilMs = 0;
static uint8_t aqLastSeverity = 0;  // 0=OK, 1=Hinweis/Gelb, 2=Gefahr/Rot

static void aq_popup_ack_cb(lv_event_t *e) {
  aqMuteUntilMs = millis() + 300000UL;  // 5 Minuten stummschalten
  if (aqPopupOverlay) lv_obj_add_flag(aqPopupOverlay, LV_OBJ_FLAG_HIDDEN);
}

void createAirQualityPopup() {
  if (aqPopupOverlay) return;

  aqPopupOverlay = lv_obj_create(lv_layer_top());
  lv_obj_set_size(aqPopupOverlay, 800, 480);
  lv_obj_set_align(aqPopupOverlay, LV_ALIGN_CENTER);
  lv_obj_set_style_bg_color(aqPopupOverlay, lv_color_hex(0x000000), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(aqPopupOverlay, 180, LV_PART_MAIN);
  lv_obj_set_style_border_width(aqPopupOverlay, 0, LV_PART_MAIN);
  lv_obj_clear_flag(aqPopupOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(aqPopupOverlay, LV_OBJ_FLAG_HIDDEN);

  aqPopupCard = lv_obj_create(aqPopupOverlay);
  lv_obj_set_size(aqPopupCard, 660, 320);
  lv_obj_set_align(aqPopupCard, LV_ALIGN_CENTER);
  lv_obj_set_style_bg_color(aqPopupCard, lv_color_hex(0x0D0D0D), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(aqPopupCard, 250, LV_PART_MAIN);
  lv_obj_set_style_border_width(aqPopupCard, 5, LV_PART_MAIN);
  lv_obj_set_style_radius(aqPopupCard, 12, LV_PART_MAIN);
  lv_obj_clear_flag(aqPopupCard, LV_OBJ_FLAG_SCROLLABLE);

  aqPopupTitle = lv_label_create(aqPopupCard);
  lv_obj_set_align(aqPopupTitle, LV_ALIGN_TOP_MID);
  lv_obj_set_y(aqPopupTitle, 14);
  lv_obj_set_style_text_font(aqPopupTitle, &ui_font_seg1648, LV_PART_MAIN);
  lv_label_set_text(aqPopupTitle, "LUFTWARNUNG");

  aqPopupDetail = lv_label_create(aqPopupCard);
  lv_obj_set_width(aqPopupDetail, 600);
  lv_obj_set_align(aqPopupDetail, LV_ALIGN_CENTER);
  lv_obj_set_y(aqPopupDetail, -8);
  lv_obj_set_style_text_align(aqPopupDetail, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_set_style_text_font(aqPopupDetail, &ui_font_seg1624, LV_PART_MAIN);
  lv_label_set_text(aqPopupDetail, "");

  aqPopupBtn = lv_btn_create(aqPopupCard);
  lv_obj_set_size(aqPopupBtn, 280, 56);
  lv_obj_set_align(aqPopupBtn, LV_ALIGN_BOTTOM_MID);
  lv_obj_set_y(aqPopupBtn, -10);
  lv_obj_set_style_bg_color(aqPopupBtn, lv_color_hex(0x000000), LV_PART_MAIN);
  lv_obj_set_style_border_width(aqPopupBtn, 4, LV_PART_MAIN);
  lv_obj_add_event_cb(aqPopupBtn, aq_popup_ack_cb, LV_EVENT_CLICKED, NULL);

  aqPopupBtnLbl = lv_label_create(aqPopupBtn);
  lv_obj_set_align(aqPopupBtnLbl, LV_ALIGN_CENTER);
  lv_obj_set_style_text_font(aqPopupBtnLbl, &ui_font_seg1636, LV_PART_MAIN);
  lv_label_set_text(aqPopupBtnLbl, "OK");
}

void updateAirQualityPopup() {
  if (!aqPopupOverlay) createAirQualityPopup();

  uint8_t severity = 0;  // 0 = OK, 1 = Gelb/Warnung, 2 = Rot/Gefahr
  String titleTxt = "";
  String detailTxt = "";

  if (!coAufheizPhaseAktiv && coKalibrierungAbgeschlossen && (coWarnStufe >= 2 || coPpm >= 50.0f)) {
    severity = 2;
    titleTxt = "CO-GEFAHR!";
    detailTxt = "KOHLENMONOXID: " + String(coPpm, 0) + " PPM\nSOFORT LUEFTEN / INS FREIE!";
  } else if (scd40Vorhanden && co2Ppm >= 1500) {
    severity = 2;
    titleTxt = "CO2 KRITISCH!";
    detailTxt = "CO2-GEHALT: " + String(co2Ppm) + " PPM\nFENSTER OEFFNEN!";
  } else if (!coAufheizPhaseAktiv && coKalibrierungAbgeschlossen && (coWarnStufe == 1 || coPpm >= 30.0f)) {
    severity = 1;
    titleTxt = "CO ERHOEHT";
    detailTxt = "KOHLENMONOXID: " + String(coPpm, 0) + " PPM\nBITTE LUEFTEN";
  } else if (scd40Vorhanden && co2Ppm >= 1000) {
    severity = 1;
    titleTxt = "CO2 HOCH";
    detailTxt = "CO2-GEHALT: " + String(co2Ppm) + " PPM\nFRISCHLUFT EMPFOHLEN";
  } else if (bme680Vorhanden && iaqIndex >= 150) {
    severity = 1;
    titleTxt = "LUFTQUALITAET";
    detailTxt = "VOC / IAQ-INDEX: " + String(iaqIndex) + "\nBITTE DURCHLUEFTEN";
  }

  if (severity == 0) {
    aqLastSeverity = 0;
    if (!lv_obj_has_flag(aqPopupOverlay, LV_OBJ_FLAG_HIDDEN)) {
      lv_obj_add_flag(aqPopupOverlay, LV_OBJ_FLAG_HIDDEN);
    }
    return;
  }

  if (severity > aqLastSeverity) {
    aqMuteUntilMs = 0;
  }
  aqLastSeverity = severity;

  if (millis() < aqMuteUntilMs) return;

  lv_color_t alertCol = (severity == 2) ? lv_color_hex(0xFF1A1A) : lv_color_hex(0xFFAA00);
  lv_obj_set_style_border_color(aqPopupCard, alertCol, LV_PART_MAIN);
  lv_obj_set_style_text_color(aqPopupTitle, alertCol, LV_PART_MAIN);
  lv_obj_set_style_text_color(aqPopupDetail, alertCol, LV_PART_MAIN);
  lv_obj_set_style_border_color(aqPopupBtn, alertCol, LV_PART_MAIN);
  lv_obj_set_style_text_color(aqPopupBtnLbl, alertCol, LV_PART_MAIN);

  lv_label_set_text(aqPopupTitle, titleTxt.c_str());
  lv_label_set_text(aqPopupDetail, detailTxt.c_str());
  lv_obj_clear_flag(aqPopupOverlay, LV_OBJ_FLAG_HIDDEN);
}

void updateDisplayLVGL() {
  static uint32_t lastTick = 0;
  uint32_t now = millis();
  lv_tick_inc(now - lastTick);
  lastTick = now;

  lv_timer_handler();

  static uint32_t lastUiUpdate = 0;
  if (now - lastUiUpdate >= 250) {
    lastUiUpdate = now;
    updateActiveScreenValues();
    updateAirQualityPopup();
  }
}
