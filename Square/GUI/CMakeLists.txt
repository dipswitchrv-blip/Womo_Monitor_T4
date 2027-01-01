SET(SOURCES ui_ScreenGPS.c
    ui_ScreenKLIMA.c
    ui_ScreenNIVELIERUNG.c
    ui_ScreenKOMPASS.c
    ui_ScreenBATTERIEN.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    fonts/ui_font_seg1624.c
    fonts/ui_font_seg1636.c
    fonts/ui_font_seg1648.c
    fonts/ui_font_seg1676.c
    fonts/ui_font_Weather108.c)

add_library(ui ${SOURCES})
