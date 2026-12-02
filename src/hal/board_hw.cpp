#include "board_hw.h"
#include <Wire.h>
#include <math.h>

static uint8_t bcdToDec(uint8_t v) { return ((v >> 4) * 10) + (v & 0x0F); }
static uint8_t decToBcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

bool BoardHW::i2cProbe(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

bool BoardHW::i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

bool BoardHW::i2cReadRegs(uint8_t addr, uint8_t reg, uint8_t* buf, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    size_t got = Wire.requestFrom(addr, (uint8_t)len);
    if (got != len) return false;
    for (size_t i = 0; i < len; ++i) {
        buf[i] = Wire.read();
    }
    return true;
}

void BoardHW::initTca9554() {
    hasTca9554_ = i2cProbe(I2C_ADDR_TCA9554);
    if (!hasTca9554_) {
        Serial.println("[HW] TCA9554 not found at 0x20 (skipping expander reset)");
        return;
    }

    // Configure pins 0 (LCD_RST), 1 (LCD_PWR), 2 (TOUCH_RST), 7 (SD_CS) as outputs
    // Register 0x03: 0 = output, 1 = input
    uint8_t dirMask = (uint8_t)(~(EXIO_LCD_RST | EXIO_LCD_PWR | EXIO_TOUCH_RST | EXIO_SD_CS));
    i2cWriteReg(I2C_ADDR_TCA9554, 0x03, dirMask);

    // Waveshare factory power/reset pulse sequence (must run BEFORE SPI init!)
    uint8_t highAll = EXIO_LCD_RST | EXIO_LCD_PWR | EXIO_TOUCH_RST | EXIO_SD_CS;
    uint8_t lowReset = EXIO_SD_CS; // pull LCD_RST, LCD_PWR, TOUCH_RST low briefly
    i2cWriteReg(I2C_ADDR_TCA9554, 0x01, highAll);
    delay(60);
    i2cWriteReg(I2C_ADDR_TCA9554, 0x01, lowReset);
    delay(150);
    i2cWriteReg(I2C_ADDR_TCA9554, 0x01, highAll);
    delay(120);

    Serial.println("[HW] TCA9554 initialized & AMOLED/Touch reset complete");
}

void BoardHW::initAxp2101() {
    hasPmic_ = i2cProbe(I2C_ADDR_AXP2101);
    if (!hasPmic_) {
        Serial.println("[HW] AXP2101 not detected at 0x34");
        return;
    }
    // Enable battery gauge / ADC monitoring (reg 0x30 bit 0 = battery voltage ADC)
    i2cWriteReg(I2C_ADDR_AXP2101, 0x30, 0x01);
    Serial.println("[HW] AXP2101 PMIC detected at 0x34");
}

void BoardHW::initQmi8658() {
    hasImu_ = i2cProbe(I2C_ADDR_QMI8658);
    if (!hasImu_) {
        Serial.println("[HW] QMI8658 IMU not detected at 0x6B");
        return;
    }
    uint8_t whoami = 0;
    i2cReadRegs(I2C_ADDR_QMI8658, 0x00, &whoami, 1);
    // CTRL1: address auto-increment
    i2cWriteReg(I2C_ADDR_QMI8658, 0x02, 0x40);
    // CTRL2: Accel ±8g, 250Hz
    i2cWriteReg(I2C_ADDR_QMI8658, 0x03, 0x25);
    // CTRL3: Gyro ±512dps, 250Hz
    i2cWriteReg(I2C_ADDR_QMI8658, 0x04, 0x55);
    // CTRL7: Enable Accel + Gyro
    i2cWriteReg(I2C_ADDR_QMI8658, 0x08, 0x03);
    Serial.printf("[HW] QMI8658 IMU initialized (WHO_AM_I=0x%02X)\n", whoami);
}

void BoardHW::initRtcFallback() {
    // Parse __TIME__ ("HH:MM:SS") as sensible default clock if RTC is unset
    const char* t = __TIME__;
    int hh = (t[0] - '0') * 10 + (t[1] - '0');
    int mm = (t[3] - '0') * 10 + (t[4] - '0');
    int ss = (t[6] - '0') * 10 + (t[7] - '0');
    fallbackBaseSec_ = hh * 3600 + mm * 60 + ss;
    fallbackBootMs_ = millis();

    hasRtc_ = i2cProbe(I2C_ADDR_PCF85063);
    if (hasRtc_) {
        uint8_t secReg = 0;
        if (i2cReadRegs(I2C_ADDR_PCF85063, 0x04, &secReg, 1)) {
            // Bit 7 (OS) = 1 means oscillator stopped / time unset -> seed with build time
            if (secReg & 0x80) {
                setRtc(hh, mm, ss);
                Serial.println("[HW] PCF85063 RTC seeded with build time");
            } else {
                Serial.println("[HW] PCF85063 RTC running");
            }
        }
    }
}

bool BoardHW::begin() {
    pinMode(PIN_BOOT_BTN, INPUT_PULLUP);
    pinMode(PIN_TOUCH_INT, INPUT_PULLUP);

    // 1. Start I2C at 400kHz
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    delay(20);

    // 2. Pulse TCA9554 reset/power BEFORE SPI & Touch probing
    initTca9554();
    initAxp2101();
    initQmi8658();
    initRtcFallback();

    // 3. Auto-detect Board Revision (V1: FT3168 @ 0x38, V2: CST820 @ 0x15)
    if (i2cProbe(I2C_ADDR_CST820)) {
        rev_ = BoardRevision::V2_CO5300_CST820;
        touchAddr_ = I2C_ADDR_CST820;
        Serial.println("[HW] Detected V2 board (CO5300 + CST820 @ 0x15)");
    } else if (i2cProbe(I2C_ADDR_FT3168)) {
        rev_ = BoardRevision::V1_SH8601_FT3168;
        touchAddr_ = I2C_ADDR_FT3168;
        Serial.println("[HW] Detected V1 board (SH8601 + FT3168 @ 0x38)");
    } else {
        // Default to V2 (all units shipped since May 2026)
        rev_ = BoardRevision::V2_CO5300_CST820;
        touchAddr_ = I2C_ADDR_CST820;
        Serial.println("[HW] Touch chip did not ACK; defaulting to V2 (CO5300)");
    }

    // 4. Initialize QSPI Display Bus
    bus_ = new Arduino_ESP32QSPI(
        PIN_LCD_CS, PIN_LCD_SCLK,
        PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3
    );

    if (rev_ == BoardRevision::V1_SH8601_FT3168) {
        gfx_ = new Arduino_SH8601(
            bus_, PIN_LCD_RST, 0 /* rotation */,
            LCD_WIDTH, LCD_HEIGHT
        );
    } else {
        // V2 CO5300 panel has a 16-column horizontal offset
        gfx_ = new Arduino_CO5300(
            bus_, PIN_LCD_RST, 0 /* rotation */,
            LCD_WIDTH, LCD_HEIGHT,
            16 /* col_offset1 */, 0 /* row_offset1 */,
            0 /* col_offset2 */, 0 /* row_offset2 */
        );
    }

    // 40MHz QSPI is within both SH8601 & CO5300 datasheet specs (~50MHz max)
    // and overlaps with Core 1 rendering for smooth ~58-60 FPS without signal glitches.
    if (!gfx_->begin(40000000)) {
        Serial.println("[HW] Display init FAILED!");
        return false;
    }

    setBrightness(220);
    gfx_->fillScreen(RGB565_BLACK);
    Serial.println("[HW] AMOLED display ready!");
    return true;
}

void BoardHW::flushFramebuffer(const uint16_t* fb) {
    if (!gfx_ || !fb) return;
    gfx_->draw16bitRGBBitmap(0, 0, const_cast<uint16_t*>(fb), LCD_WIDTH, LCD_HEIGHT);
}

void BoardHW::flushRect(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint16_t* pixels) {
    if (!gfx_ || !pixels) return;
    gfx_->draw16bitRGBBitmap(x, y, const_cast<uint16_t*>(pixels), w, h);
}

void BoardHW::setBrightness(uint8_t level) {
    if (!bus_) return;
    bus_->beginWrite();
    bus_->writeC8D8(0x51, level); // MIPI DCS WRDISBV (works on both SH8601 & CO5300)
    bus_->endWrite();
}

void BoardHW::displaySleep(bool sleep) {
    if (!gfx_) return;
    if (sleep) {
        gfx_->displayOff();
    } else {
        gfx_->displayOn();
    }
}

void BoardHW::pollTouch(TouchState& ts) {
    ts.justPressed = false;
    ts.justReleased = false;
    ts.swipeDir = 0;
    ts.dx = 0;
    ts.dy = 0;

    uint8_t data[5] = {0};
    bool ok = i2cReadRegs(touchAddr_, 0x02, data, 5);
    uint8_t points = ok ? (data[0] & 0x0F) : 0;

    if (points > 0 && points <= 2) {
        int16_t rawX = ((data[1] & 0x0F) << 8) | data[2];
        int16_t rawY = ((data[3] & 0x0F) << 8) | data[4];
        rawX = constrain(rawX, 0, LCD_WIDTH - 1);
        rawY = constrain(rawY, 0, LCD_HEIGHT - 1);

        if (!ts.touching) {
            ts.touching = true;
            ts.justPressed = true;
            ts.startX = rawX;
            ts.startY = rawY;
            ts.x = rawX;
            ts.y = rawY;
            ts.pressStartMs = millis();
        } else {
            ts.dx = rawX - ts.x;
            ts.dy = rawY - ts.y;
            ts.x = rawX;
            ts.y = rawY;
        }
    } else if (ts.touching) {
        ts.touching = false;
        ts.justReleased = true;
        int16_t totalDx = ts.x - ts.startX;
        int16_t totalDy = ts.y - ts.startY;
        uint32_t dur = millis() - ts.pressStartMs;
        // Horizontal swipe detection (fast & clearly horizontal)
        if (dur < 550 && abs(totalDx) > 65 && abs(totalDx) > abs(totalDy) * 1.4f) {
            ts.swipeDir = (totalDx > 0) ? 1 : -1;
        }
    }
}

void BoardHW::pollImu(ImuState& imu) {
    imu.available = hasImu_;
    imu.shakeDetected = false;
    if (!hasImu_) return;

    uint8_t buf[6];
    if (!i2cReadRegs(I2C_ADDR_QMI8658, 0x35, buf, 6)) return;

    int16_t rx = (int16_t)((buf[1] << 8) | buf[0]);
    int16_t ry = (int16_t)((buf[3] << 8) | buf[2]);
    int16_t rz = (int16_t)((buf[5] << 8) | buf[4]);

    // ±8g -> 4096 LSB per g
    imu.ax = rx / 4096.0f;
    imu.ay = ry / 4096.0f;
    imu.az = rz / 4096.0f;

    // Smooth low-pass tilt for subtle 3D parallax
    float targetTx = constrain(imu.ax * 1.6f, -1.0f, 1.0f);
    float targetTy = constrain(imu.ay * 1.6f, -1.0f, 1.0f);
    imu.tiltX += (targetTx - imu.tiltX) * 0.14f;
    imu.tiltY += (targetTy - imu.tiltY) * 0.14f;

    // Shake detection: total acceleration magnitude > 2.25g with cooldown
    float mag = sqrtf(imu.ax * imu.ax + imu.ay * imu.ay + imu.az * imu.az);
    uint32_t now = millis();
    if (mag > 2.25f && (now - lastShakeMs_) > 1100) {
        lastShakeMs_ = now;
        imu.shakeDetected = true;
    }
}

void BoardHW::readRtc(RtcTime& t) {
    if (hasRtc_) {
        uint8_t buf[7];
        if (i2cReadRegs(I2C_ADDR_PCF85063, 0x04, buf, 7)) {
            t.second  = bcdToDec(buf[0] & 0x7F);
            t.minute  = bcdToDec(buf[1] & 0x7F);
            t.hour    = bcdToDec(buf[2] & 0x3F);
            t.day     = bcdToDec(buf[3] & 0x3F);
            t.weekday = buf[4] & 0x07;
            t.month   = bcdToDec(buf[5] & 0x1F);
            t.year    = 2000 + bcdToDec(buf[6]);
            return;
        }
    }
    uint32_t elapsed = (millis() - fallbackBootMs_) / 1000;
    uint32_t total = (fallbackBaseSec_ + elapsed) % 86400;
    t.hour = total / 3600;
    t.minute = (total % 3600) / 60;
    t.second = total % 60;
    t.day = 1;
    t.month = 12;
    t.year = 2026;
    t.weekday = 2;
}

void BoardHW::setRtc(uint8_t hour, uint8_t minute, uint8_t second) {
    fallbackBaseSec_ = hour * 3600 + minute * 60 + second;
    fallbackBootMs_ = millis();
    if (!hasRtc_) return;

    Wire.beginTransmission(I2C_ADDR_PCF85063);
    Wire.write(0x04);
    Wire.write(decToBcd(second) & 0x7F);
    Wire.write(decToBcd(minute) & 0x7F);
    Wire.write(decToBcd(hour) & 0x3F);
    Wire.endTransmission();
}

void BoardHW::readBattery(BatteryState& bat) {
    bat.available = hasPmic_;
    if (!hasPmic_) {
        bat.percent = 100;
        bat.charging = false;
        bat.usbPresent = true;
        return;
    }
    uint8_t st1 = 0, st2 = 0, soc = 100;
    if (i2cReadRegs(I2C_ADDR_AXP2101, 0x00, &st1, 1)) {
        bat.usbPresent = (st1 & (1 << 5)) != 0;
    }
    if (i2cReadRegs(I2C_ADDR_AXP2101, 0x01, &st2, 1)) {
        uint8_t chg = (st2 >> 5) & 0x03;
        bat.charging = (chg == 1);
    }
    if (i2cReadRegs(I2C_ADDR_AXP2101, 0xA4, &soc, 1)) {
        bat.percent = constrain((int)soc, 0, 100);
    }
}

bool BoardHW::bootButtonPressed() {
    bool pressed = (digitalRead(PIN_BOOT_BTN) == LOW);
    bool edge = pressed && !lastBootBtn_;
    lastBootBtn_ = pressed;
    return edge;
}
