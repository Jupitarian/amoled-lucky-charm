#pragma once
#include <stdint.h>
#include "../hal/board_hw.h"

class PowerMgr {
public:
    void begin(BoardHW* hw);
    void notifyActivity();
    void update();

    bool isDimmed() const { return dimmed_; }

private:
    void enterLightSleep();

    BoardHW* hw_ = nullptr;
    uint32_t lastActivityMs_ = 0;
    uint8_t curBrightness_ = 232;
    uint8_t targetBrightness_ = 232;
    bool dimmed_ = false;

    static constexpr uint32_t DIM_AFTER_MS   = 15000; // 15s auto-dim
    static constexpr uint32_t SLEEP_AFTER_MS = 30000; // 30s light sleep
    static constexpr uint8_t  BRI_ACTIVE     = 232;
    static constexpr uint8_t  BRI_DIM        = 55;
};
