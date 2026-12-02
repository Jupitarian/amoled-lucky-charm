#include "power_mgr.h"
#include <esp_sleep.h>
#include <driver/gpio.h>

void PowerMgr::begin(BoardHW* hw) {
    hw_ = hw;
    lastActivityMs_ = millis();
    curBrightness_ = BRI_ACTIVE;
    targetBrightness_ = BRI_ACTIVE;
    dimmed_ = false;
}

void PowerMgr::notifyActivity() {
    lastActivityMs_ = millis();
    dimmed_ = false;
    targetBrightness_ = BRI_ACTIVE;
}

void PowerMgr::enterLightSleep() {
    if (!hw_) return;
    Serial.println("[PWR] Entering light sleep (wake on touch GPIO21 or BOOT GPIO0)");
    Serial.flush();

    hw_->displaySleep(true);

    // Configure wake-on-touch (GPIO 21 LOW) and wake-on-BOOT (GPIO 0 LOW)
    gpio_wakeup_enable((gpio_num_t)PIN_TOUCH_INT, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable((gpio_num_t)PIN_BOOT_BTN, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    esp_light_sleep_start();

    // Woke up!
    hw_->displaySleep(false);
    curBrightness_ = BRI_ACTIVE;
    targetBrightness_ = BRI_ACTIVE;
    hw_->setBrightness(curBrightness_);
    dimmed_ = false;
    lastActivityMs_ = millis();
    Serial.println("[PWR] Woke from light sleep!");
}

void PowerMgr::update() {
    if (!hw_) return;
    uint32_t idleMs = millis() - lastActivityMs_;

    if (idleMs >= SLEEP_AFTER_MS) {
        enterLightSleep();
        return;
    }

    if (idleMs >= DIM_AFTER_MS) {
        dimmed_ = true;
        targetBrightness_ = BRI_DIM;
    } else {
        dimmed_ = false;
        targetBrightness_ = BRI_ACTIVE;
    }

    if (curBrightness_ != targetBrightness_) {
        int diff = (int)targetBrightness_ - (int)curBrightness_;
        int step = constrain(diff, -12, 12);
        curBrightness_ = (uint8_t)((int)curBrightness_ + step);
        hw_->setBrightness(curBrightness_);
    }
}
