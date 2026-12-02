#include "hw_hooks.h"

void HwHooks::playChime(ChimeType type) {
    // Stub hook: wire to onboard ES8311 I2S codec or external piezo/haptic motor.
    // Kept non-blocking (<1ms) so 60 FPS LVGL animations never stutter.
    (void)type;
}

bool HwHooks::pollShakeToReroll(BoardHW* hw, ImuState& imu) {
    if (!hw) return false;
    hw->pollImu(imu);
    return imu.shakeDetected;
}
