#include <Arduino.h>
#include <lvgl.h>
#include "hal/board_config.h"
#include "hal/board_hw.h"
#include "hal/lvgl_port.h"
#include "sys/storage.h"
#include "sys/power_mgr.h"
#include "sys/hw_hooks.h"
#include "ui/charm_ui.h"

static BoardHW hw;
static PowerMgr powerMgr;
static CharmSaveData saveData;
static CharmUI ui;

static ImuState imuState;
static RtcTime rtcTime;
static BatteryState batState;

static uint32_t lastFrameUs = 0;
static uint32_t lastSlowPollMs = 0;

// Optional USB Serial command: "TIME HH:MM:SS" to sync the onboard PCF85063 RTC
static void handleSerialCommands() {
    if (!Serial.available()) return;
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.startsWith("TIME ")) {
        int hh = 0, mm = 0, ss = 0;
        if (sscanf(line.c_str() + 5, "%d:%d:%d", &hh, &mm, &ss) == 3) {
            hw.setRtc((uint8_t)constrain(hh, 0, 23),
                      (uint8_t)constrain(mm, 0, 59),
                      (uint8_t)constrain(ss, 0, 59));
            Serial.printf("[RTC] Synced to %02d:%02d:%02d\n", hh, mm, ss);
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(250);
    Serial.println("\n=== Cozy Digital Lucky Charm (LVGL 8.3) ===");

    if (!hw.begin()) {
        Serial.println("[ERR] Hardware init failed!");
        while (true) delay(1000);
    }

    if (!LvglPort::begin(&hw)) {
        Serial.println("[ERR] LVGL init failed!");
        while (true) delay(1000);
    }

    CharmStorage::begin(saveData);
    powerMgr.begin(&hw);

    hw.readRtc(rtcTime);
    hw.readBattery(batState);

    if (!ui.begin(&saveData)) {
        Serial.println("[ERR] CharmUI init failed!");
        while (true) delay(1000);
    }

    lastFrameUs = micros();
    Serial.printf("[OK] Ready! Companion=%u Stars=%u Fortune=%u%%\n",
                  saveData.companionId, saveData.starCount, saveData.fortuneScore);
}

void loop() {
    uint32_t nowUs = micros();
    float dt = (nowUs - lastFrameUs) * 1e-6f;
    lastFrameUs = nowUs;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f)  dt = 0.05f;

    // 1. Run LVGL timer/render + touch indev polling (~60 FPS)
    lv_timer_handler();
    const TouchState& touch = LvglPort::lastTouch();
    bool bootBtn = hw.bootButtonPressed();

    // 2. Optional IMU shake-to-reroll fortune hook
    bool shaken = HwHooks::pollShakeToReroll(&hw, imuState);

    if (touch.touching || touch.justPressed || bootBtn || shaken) {
        powerMgr.notifyActivity();
    }
    if (shaken) {
        ui.triggerDailyLuckDraw();
    }

    // 3. Slow sensor poll (RTC, Battery, USB Serial) once per second
    uint32_t nowMs = millis();
    if (nowMs - lastSlowPollMs >= 1000) {
        lastSlowPollMs = nowMs;
        hw.readRtc(rtcTime);
        hw.readBattery(batState);
        handleSerialCommands();
    }

    // 4. Update UI animations, gestures, particles & power management
    ui.update(dt, touch, rtcTime, batState, powerMgr.isDimmed(), bootBtn);
    powerMgr.update();

    // Pace cleanly to ~60 FPS
    uint32_t elapsedUs = micros() - nowUs;
    if (elapsedUs < FRAME_BUDGET_US) {
        uint32_t waitMs = (FRAME_BUDGET_US - elapsedUs) / 1000;
        if (waitMs > 0) delay(waitMs);
    }
}
