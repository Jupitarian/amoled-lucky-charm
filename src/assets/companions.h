#pragma once
#include <lvgl.h>
#include <stdint.h>

enum class CompanionType : uint8_t {
    SHIBA_PUPPY = 0,
    CALICO_CAT  = 1,
    STAR_SPIRIT = 2,
    COUNT       = 3
};

enum class CompanionMood : uint8_t {
    IDLE = 0,
    HAPPY,    // Tap bounce / cat batting star / shooting star
    PETTED,   // Rubbing: heart eyes (Shiba) or happy closed eyes (Cat/Star)
    SLEEPY    // Low-power / 15s idle: purring + floating Zzz
};

// Clean sprite-sheet-ready interface: currently renders kawaii-minimalist vector/canvas
// sprites into a PSRAM LV_IMG_CF_TRUE_COLOR_ALPHA buffer at 20 FPS.
// To swap in final PNG/RLE sprite sheets later, simply return your C-array lv_img_dsc_t*
// from imageDesc() for each (CompanionType, CompanionMood, frameIdx).
class CompanionRenderer {
public:
    static constexpr int SPRITE_SIZE = 180;

    bool begin();
    void renderFrame(CompanionType type, CompanionMood mood, float timeSec);

    const lv_img_dsc_t* imageDesc() const { return &imgDsc_; }
    static const char* name(CompanionType type);
    static uint32_t glowHex(CompanionType type);

private:
    void clearBuf();
    void blendPx(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void fillCircle(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void fillEllipse(float cx, float cy, float rx, float ry, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void fillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void drawCapsule(float x0, float y0, float x1, float y1, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void drawArc(float cx, float cy, float rx, float ry, float a0Deg, float a1Deg, float thick, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void drawHeart(float cx, float cy, float size, uint8_t r, uint8_t g, uint8_t b);
    void drawStar5(float cx, float cy, float outerR, float innerR, float rotRad, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void drawMiniZzz(float x, float y, float scale, uint8_t a);
    void drawGlow(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t maxA);

    void drawShiba(CompanionMood mood, float t);
    void drawCat(CompanionMood mood, float t);
    void drawStarSpirit(CompanionMood mood, float t);

    uint8_t* buf_ = nullptr; // LV_IMG_CF_TRUE_COLOR_ALPHA (3 bytes/px in PSRAM)
    lv_img_dsc_t imgDsc_{};
};
