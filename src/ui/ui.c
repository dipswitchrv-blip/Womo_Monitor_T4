#include "ui.h"
#include "ui_helpers.h"

lv_obj_t * ui____initial_actions0;

#if LV_COLOR_DEPTH != 16
    #error "LV_COLOR_DEPTH should be 16bit to match SquareLine Studio's settings"
#endif
#if LV_COLOR_16_SWAP != 0
    #error "LV_COLOR_16_SWAP should be 0 to match SquareLine Studio's settings"
#endif

void ui_init(void)
{
    lv_disp_t * dispp = lv_disp_get_default();
    lv_theme_t * theme = lv_theme_default_init(
        dispp,
        lv_palette_main(LV_PALETTE_BLUE),
        lv_palette_main(LV_PALETTE_RED),
        true,
        LV_FONT_DEFAULT
    );
    lv_disp_set_theme(dispp, theme);

    // Alle 12 Screens initialisieren
    ui_ScreenHOME_screen_init();
    ui_ScreenBATTERIEN_screen_init();
    ui_ScreenGPS_screen_init();
    ui_ScreenKLIMA_screen_init();
    ui_ScreenWETTER_screen_init();
    ui_ScreenKOMPASS_screen_init();
    ui_ScreenNIVELIERUNG_screen_init();
    ui_ScreenFARBEN_screen_init();
    ui_ScreenNACHRICHTEN_screen_init();
    ui_ScreenSETTINGS_screen_init();
    ui_ScreenINFO_screen_init();
    ui_ScreenRESET_screen_init();

    ui____initial_actions0 = lv_obj_create(NULL);

    // Mit dem Hauptmenü (ScreenHOME) starten!
    lv_disp_load_scr(ui_ScreenHOME);
}
