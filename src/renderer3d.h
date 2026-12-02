#pragma once
#include <Arduino.h>
#include <stdint.h>
#include "board_config.h"

enum class CharmExpression {
    HEART_EYES,   // Glossy 3D heart eyes + happy open mouth & tongue (signature look)
    STARTLED,     // Wide eyes looking at finger + "O" mouth while escaping
    GIGGLE,       // Happy squinting ^ ^ eyes + rosy cheeks after dodging
    LUCKY_STAR,   // 3D golden star eyes (fortune / combo celebration)
    SLEEPY        // Cozy half-closed eyes when idle
};

struct SpriteRGBA {
    int w = 0;
    int h = 0;
    uint16_t* rgb = nullptr;  // RGB565 (little-endian for Arduino_GFX)
    uint8_t* alpha = nullptr; // 0..255
};

struct Sparkle {
    float x, y;
    float vx, vy;
    float life;     // 0..1
    float maxLife;
    float size;     // 0.35..1.35
    float phase;
    uint16_t color;
    bool burst;     // true = particle burst, false = ambient ambient twinkle
};

class Renderer3D {
public:
    bool begin();

    // Fast RGB565 color helpers
    static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
        return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
    }

    // Clear framebuffer to pure AMOLED black (0x0000)
    void clear(uint16_t* fb);

    // Draw soft ambient radial glow behind charm (additive)
    void drawAura(uint16_t* fb, int cx, int cy, uint16_t tintColor, uint8_t intensity);

    // Draw modern frosted glassmorphic rounded pill/card
    void drawGlassCard(uint16_t* fb, int x, int y, int w, int h, int radius,
                       uint16_t tintColor, uint8_t fillAlpha, uint8_t borderAlpha = 110);

    // Draw the 3D glossy clay charm with squash/stretch, eye-tracking, and expression
    void drawCharm3D(uint16_t* fb, float cx, float cy,
                     float scaleX, float scaleY,
                     float lookX, float lookY,
                     CharmExpression expr, float animTimeSec, float blinkAmount);

    // Draw twinkling 4-point sparkle (additive glow)
    void drawSparkle(uint16_t* fb, float cx, float cy, float scale, uint16_t color, uint8_t alpha);

    // Crisp geometric rounded text & modern large clock digits
    void drawText(uint16_t* fb, int x, int y, const char* text, uint16_t color, int scale = 2, uint8_t alpha = 255);
    void drawTextCentered(uint16_t* fb, int cx, int y, const char* text, uint16_t color, int scale = 2, uint8_t alpha = 255);
    void drawClockDigits(uint16_t* fb, int cx, int cy, uint8_t hour, uint8_t minute,
                         bool colonOn, int scale, uint16_t color);

    // Small UI helpers
    void drawBatteryIcon(uint16_t* fb, int x, int y, int percent, bool charging);
    void drawPageDots(uint16_t* fb, int cx, int y, int current, int total);
    void drawFilledCircleAA(uint16_t* fb, float cx, float cy, float r, uint16_t color, uint8_t alpha);

private:
    void bakeCharmBody();
    void bakeHeartSprite();
    void bakeStarSprite();
    void bakeEyeWhiteSprite();
    void bakeAuraSprite();
    void bakeSparkleSprite();

    void blitSpriteScaled(uint16_t* fb, const SpriteRGBA& sp, float cx, float cy,
                          float scaleX, float scaleY, uint8_t globalAlpha = 255);
    void blitSpriteTintedAdd(uint16_t* fb, const uint8_t* mask, int sw, int sh,
                             float cx, float cy, float scale, uint16_t color, uint8_t alpha);

    void drawThickArc(uint16_t* fb, float cx, float cy, float rx, float ry,
                      float startDeg, float endDeg, float thickness, uint16_t color, uint8_t alpha);
    void drawRoundedCapsule(uint16_t* fb, float x0, float y0, float x1, float y1,
                            float r, uint16_t color, uint8_t alpha);
    void drawModernDigit(uint16_t* fb, int x, int y, int digit, int w, int h, int thick, uint16_t color);

    SpriteRGBA bodySp_;
    SpriteRGBA heartSp_;
    SpriteRGBA starSp_;
    SpriteRGBA eyeSp_;

    int auraSize_ = 220;
    uint8_t* auraMask_ = nullptr;

    int sparkleSize_ = 28;
    uint8_t* sparkleMask_ = nullptr;
};
