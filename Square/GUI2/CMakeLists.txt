SET(SOURCES ui_ScreenHOME.c
    ui_ScreenFARBEN.c
    ui_ScreenNACHRICHTEN.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    fonts/ui_font_seg1624.c
    fonts/ui_font_seg1636.c
    fonts/ui_font_seg1648.c
    fonts/ui_font_seg1676.c
    fonts/ui_font_Weather108.c)

add_library(ui ${SOURCES})
