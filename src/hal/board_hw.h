#pragma once
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "board_config.h"

enum class BoardRevision {
    V1_SH8601_FT3168,
    V2_CO5300_CST820
};

struct TouchState {
    bool touching = false;
    bool justPressed = false;
    bool justReleased = false;
    int16_t x = LCD_WIDTH / 2;
    int16_t y = LCD_HEIGHT / 2;
    int16_t startX = 0;
    int16_t startY = 0;
    int16_t dx = 0;
    int16_t dy = 0;
    uint32_t pressStartMs = 0;
    int8_t swipeDir = 0; // -1 = left, +1 = right, 0 = none
};

struct ImuState {
    bool available = false;
    float ax = 0.0f; // g
    float ay = 0.0f;
    float az = 1.0f;
    float tiltX = 0.0f; // smoothed -1..+1
    float tiltY = 0.0f; // smoothed -1..+1
    bool shakeDetected = false;
};

struct RtcTime {
    uint8_t hour = 12;
    uint8_t minute = 0;
    uint8_t second = 0;
    uint8_t day = 1;
    uint8_t month = 12;
    uint16_t year = 2026;
    uint8_t weekday = 2; // 0=Sun..6=Sat
};

struct BatteryState {
    bool available = false;
    int percent = 100;
    bool charging = false;
    bool usbPresent = false;
};

class BoardHW {
public:
    bool begin();

    BoardRevision revision() const { return rev_; }
    Arduino_GFX* gfx() const { return gfx_; }

    // Flush full 368x448 RGB565 framebuffer or partial dirty rect over QSPI DMA
    void flushFramebuffer(const uint16_t* fb);
    void flushRect(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint16_t* pixels);

    // Brightness: 0..255 (AMOLED panel DCS 0x51 command) & panel sleep control
    void setBrightness(uint8_t level);
    void displaySleep(bool sleep);

    // Polling peripherals
    void pollTouch(TouchState& ts);
    void pollImu(ImuState& imu);
    void readRtc(RtcTime& t);
    void setRtc(uint8_t hour, uint8_t minute, uint8_t second);
    void readBattery(BatteryState& bat);

    bool bootButtonPressed();

private:
    bool i2cProbe(uint8_t addr);
    bool i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val);
    bool i2cReadRegs(uint8_t addr, uint8_t reg, uint8_t* buf, size_t len);

    void initTca9554();
    void initAxp2101();
    void initQmi8658();
    void initRtcFallback();

    BoardRevision rev_ = BoardRevision::V2_CO5300_CST820;
    uint8_t touchAddr_ = I2C_ADDR_CST820;
    bool hasTca9554_ = false;
    bool hasImu_ = false;
    bool hasRtc_ = false;
    bool hasPmic_ = false;

    Arduino_DataBus* bus_ = nullptr;
    Arduino_GFX* gfx_ = nullptr;

    uint32_t lastShakeMs_ = 0;
    uint32_t fallbackBaseSec_ = 12 * 3600;
    uint32_t fallbackBootMs_ = 0;
    bool lastBootBtn_ = false;
};
