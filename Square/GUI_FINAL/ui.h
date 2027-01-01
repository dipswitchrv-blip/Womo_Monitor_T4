#ifndef _WOMOMONITOR_UI_H
#define _WOMOMONITOR_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "ui_helpers.h"
#include "ui_events.h"

// Alle 11 Screens aus Projekt 1, 2 und 3
#include "ui_ScreenHOME.h"
#include "ui_ScreenBATTERIEN.h"
#include "ui_ScreenGPS.h"
#include "ui_ScreenKLIMA.h"
#include "ui_ScreenKOMPASS.h"
#include "ui_ScreenNIVELIERUNG.h"
#include "ui_ScreenFARBEN.h"
#include "ui_ScreenNACHRICHTEN.h"
#include "ui_ScreenSETTINGS.h"
#include "ui_ScreenINFO.h"
#include "ui_ScreenRESET.h"

// Deine 4 gemeinsamen 16-Segment-Schriftarten
LV_FONT_DECLARE(ui_font_seg1624);
LV_FONT_DECLARE(ui_font_seg1636);
LV_FONT_DECLARE(ui_font_seg1648);
LV_FONT_DECLARE(ui_font_seg1676);

extern lv_obj_t * ui____initial_actions0;

void ui_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
