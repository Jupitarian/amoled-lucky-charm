#pragma once
#include <lvgl.h>
#include "board_hw.h"

namespace LvglPort {
    // Initialize LVGL 8.3 with double PSRAM draw buffers, SH8601/CO5300 even-pixel
    // rounder callback, QSPI DMA flush callback, and 16ms touch polling indev.
    bool begin(BoardHW* hw);

    // Latest raw touch snapshot updated on every LVGL indev poll
    const TouchState& lastTouch();
}
