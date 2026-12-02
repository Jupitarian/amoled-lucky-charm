#pragma once
#include <stdint.h>

// =============================================================================
// Waveshare ESP32-S3-Touch-AMOLED-1.8 (V1 & V2 Auto-Detected)
// =============================================================================

// Display geometry (368x448 AMOLED with ~55px rounded glass corners)
static constexpr int LCD_WIDTH  = 368;
static constexpr int LCD_HEIGHT = 448;
static constexpr int LCD_CORNER_RADIUS = 55;

// QSPI Display Pins (shared by V1 SH8601 and V2 CO5300)
static constexpr int PIN_LCD_CS   = 12;
static constexpr int PIN_LCD_SCLK = 11;
static constexpr int PIN_LCD_D0   = 4;
static constexpr int PIN_LCD_D1   = 5;
static constexpr int PIN_LCD_D2   = 6;
static constexpr int PIN_LCD_D3   = 7;
static constexpr int PIN_LCD_RST  = -1; // Controlled via TCA9554 pin 0

// I2C Bus Pins (shared by TCA9554, Touch, IMU, RTC, PMIC)
static constexpr int PIN_I2C_SDA = 15;
static constexpr int PIN_I2C_SCL = 14;

// Touch & Buttons
static constexpr int PIN_TOUCH_INT = 21;
static constexpr int PIN_BOOT_BTN  = 0;

// I2C Device Addresses
static constexpr uint8_t I2C_ADDR_TCA9554  = 0x20;
static constexpr uint8_t I2C_ADDR_AXP2101  = 0x34;
static constexpr uint8_t I2C_ADDR_PCF85063 = 0x51;
static constexpr uint8_t I2C_ADDR_QMI8658  = 0x6B;
static constexpr uint8_t I2C_ADDR_FT3168   = 0x38; // V1 board
static constexpr uint8_t I2C_ADDR_CST820   = 0x15; // V2 board

// TCA9554 Expander Bit Masks
static constexpr uint8_t EXIO_LCD_RST   = (1 << 0);
static constexpr uint8_t EXIO_LCD_PWR   = (1 << 1);
static constexpr uint8_t EXIO_TOUCH_RST = (1 << 2);
static constexpr uint8_t EXIO_SD_CS     = (1 << 7);

// Target Frame Rate
static constexpr int TARGET_FPS = 60;
static constexpr uint32_t FRAME_BUDGET_US = 1000000 / TARGET_FPS;
