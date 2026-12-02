#include "lvgl_port.h"
#include <esp_heap_caps.h>

namespace {
    BoardHW* s_hw = nullptr;
    lv_disp_draw_buf_t s_drawBuf;
    lv_disp_drv_t s_dispDrv;
    lv_indev_drv_t s_indevDrv;
    lv_color_t* s_buf1 = nullptr;
    lv_color_t* s_buf2 = nullptr;
    TouchState s_touch;

    // SH8601 & CO5300 AMOLED controllers require even column/row start & even width/height
    void dispRounderCb(lv_disp_drv_t* drv, lv_area_t* area) {
        (void)drv;
        area->x1 = area->x1 & ~1;
        area->y1 = area->y1 & ~1;
        area->x2 = area->x2 | 1;
        area->y2 = area->y2 | 1;
        if (area->x2 >= LCD_WIDTH)  area->x2 = LCD_WIDTH - 1;
        if (area->y2 >= LCD_HEIGHT) area->y2 = LCD_HEIGHT - 1;
    }

    void dispFlushCb(lv_disp_drv_t* disp, const lv_area_t* area, lv_color_t* color_p) {
        if (s_hw) {
            uint16_t w = (uint16_t)(area->x2 - area->x1 + 1);
            uint16_t h = (uint16_t)(area->y2 - area->y1 + 1);
            s_hw->flushRect(area->x1, area->y1, w, h, (const uint16_t*)color_p);
        }
        lv_disp_flush_ready(disp);
    }

    void touchReadCb(lv_indev_drv_t* indev, lv_indev_data_t* data) {
        (void)indev;
        if (s_hw) {
            s_hw->pollTouch(s_touch);
        }
        if (s_touch.touching) {
            data->state = LV_INDEV_STATE_PRESSED;
            data->point.x = s_touch.x;
            data->point.y = s_touch.y;
        } else {
            data->state = LV_INDEV_STATE_RELEASED;
        }
    }
}

bool LvglPort::begin(BoardHW* hw) {
    s_hw = hw;
    lv_init();

    // Allocate two 368x120 (~88KB each) RGB565 double buffers in OPI PSRAM
    // Partial dirty-rect flushing keeps UI & particles snappy at 45-60 FPS.
    const uint32_t bufPixels = LCD_WIDTH * 120;
    s_buf1 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_buf2 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_buf1 || !s_buf2) {
        Serial.println("[LVGL] PSRAM draw buffer alloc failed!");
        return false;
    }

    lv_disp_draw_buf_init(&s_drawBuf, s_buf1, s_buf2, bufPixels);

    lv_disp_drv_init(&s_dispDrv);
    s_dispDrv.hor_res = LCD_WIDTH;
    s_dispDrv.ver_res = LCD_HEIGHT;
    s_dispDrv.flush_cb = dispFlushCb;
    s_dispDrv.rounder_cb = dispRounderCb;
    s_dispDrv.draw_buf = &s_drawBuf;
    lv_disp_drv_register(&s_dispDrv);

    lv_indev_drv_init(&s_indevDrv);
    s_indevDrv.type = LV_INDEV_TYPE_POINTER;
    s_indevDrv.read_cb = touchReadCb;
    lv_indev_drv_register(&s_indevDrv);

    Serial.println("[LVGL] Initialized (368x448, double PSRAM buffers, 16ms tick)");
    return true;
}

const TouchState& LvglPort::lastTouch() {
    return s_touch;
}
