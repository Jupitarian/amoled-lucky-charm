#pragma once
#include <stdint.h>
#include "../hal/board_hw.h"

enum class ChimeType : uint8_t {
    TAP_SPARKLE,
    PET_PURR,
    FORTUNE_DRAW,
    STAR_COLLECTED,
    COMPANION_SWAP
};

namespace HwHooks {
    // Optional haptic/piezo/ES8311 audio chime hook — replace stub body with
    // I2S ES8311 synth or piezo PWM buzz when ready.
    void playChime(ChimeType type);

    // Optional IMU shake callback hook (wired to QMI8658 in main loop)
    bool pollShakeToReroll(BoardHW* hw, ImuState& imu);
}
