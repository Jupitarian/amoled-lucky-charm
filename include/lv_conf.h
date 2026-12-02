#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/* Color depth: 16 (RGB565) */
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

/* Memory: Use custom allocator backed by ESP32-S3 PSRAM / heap */
#define LV_MEM_CUSTOM 1
#if LV_MEM_CUSTOM == 1
    #define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
    #define LV_MEM_CUSTOM_ALLOC   malloc
    #define LV_MEM_CUSTOM_FREE    free
    #define LV_MEM_CUSTOM_REALLOC realloc
#endif

/* Display refresh & input read period: 16ms (~60 FPS) */
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 16

/* Custom tick source using Arduino millis() */
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

#define LV_DPI_DEF 260

/* Rendering optimizations */
#define LV_DRAW_COMPLEX 1
#define LV_SHADOW_CACHE_SIZE 0
#define LV_CIRCLE_CACHE_SIZE 4
#define LV_IMG_CACHE_DEF_SIZE 4
#define LV_DISP_ROT_MAX_BUF (10 * 1024)

/* Logging */
#define LV_USE_LOG 0

/* Assertions */
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

/* Anti-aliased 4-bit geometric sans-serif fonts (14, 16, 20, 24, 28px) */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_DEFAULT &lv_font_montserrat_16

/* Widgets */
#define LV_USE_ARC        1
#define LV_USE_BAR        1
#define LV_USE_BTN        1
#define LV_USE_CANVAS     1
#define LV_USE_IMG        1
#define LV_USE_LABEL      1
#define LV_USE_LINE       1
#define LV_USE_OBJ        1
#define LV_USE_SLIDER     0
#define LV_USE_SWITCH     0
#define LV_USE_TEXTAREA   0

/* Extra widgets & layouts */
#define LV_USE_FLEX       1
#define LV_USE_GRID       0
#define LV_USE_TILEVIEW   0
#define LV_USE_MSGBOX     0
#define LV_USE_SPINNER    0
#define LV_USE_ANIMIMG    0
#define LV_USE_KEYBOARD   0
#define LV_USE_SPINBOX    0
#define LV_USE_CALENDAR   0
#define LV_USE_CHART      0
#define LV_USE_COLORWHEEL 0
#define LV_USE_IMGBTN     0
#define LV_USE_LED        0
#define LV_USE_LIST       0
#define LV_USE_MENU       0
#define LV_USE_METER      0
#define LV_USE_SPAN       0
#define LV_USE_TABVIEW    0
#define LV_USE_WIN        0

/* Theme */
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_BASIC   0

/* Performance monitor (set to 1 to overlay FPS/CPU on screen) */
#define LV_USE_PERF_MONITOR 0

#endif /* LV_CONF_H */
