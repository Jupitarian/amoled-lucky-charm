#include "companions.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline uint16_t to565(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
}

const char* CompanionRenderer::name(CompanionType type) {
    switch (type) {
        case CompanionType::SHIBA_PUPPY: return "Mochi Shiba";
        case CompanionType::CALICO_CAT:  return "Yuzu Calico";
        case CompanionType::STAR_SPIRIT: return "Lumi Star";
        default: return "Charm";
    }
}

uint32_t CompanionRenderer::glowHex(CompanionType type) {
    switch (type) {
        case CompanionType::SHIBA_PUPPY: return 0xFFB85C;
        case CompanionType::CALICO_CAT:  return 0xFF9AC6;
        case CompanionType::STAR_SPIRIT: return 0x8BE4FF;
        default: return 0xFFD66B;
    }
}

bool CompanionRenderer::begin() {
    size_t bytes = SPRITE_SIZE * SPRITE_SIZE * LV_IMG_PX_SIZE_ALPHA_BYTE;
    buf_ = (uint8_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf_) buf_ = (uint8_t*)malloc(bytes);
    if (!buf_) return false;

    memset(&imgDsc_, 0, sizeof(imgDsc_));
    imgDsc_.header.always_zero = 0;
    imgDsc_.header.w = SPRITE_SIZE;
    imgDsc_.header.h = SPRITE_SIZE;
    imgDsc_.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    imgDsc_.data_size = bytes;
    imgDsc_.data = buf_;

    clearBuf();
    return true;
}

void CompanionRenderer::clearBuf() {
    if (!buf_) return;
    memset(buf_, 0, SPRITE_SIZE * SPRITE_SIZE * LV_IMG_PX_SIZE_ALPHA_BYTE);
}

void CompanionRenderer::blendPx(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || x >= SPRITE_SIZE || y < 0 || y >= SPRITE_SIZE || a == 0) return;
    uint8_t* p = buf_ + (y * SPRITE_SIZE + x) * LV_IMG_PX_SIZE_ALPHA_BYTE;
    uint8_t da = p[2];

    if (a >= 250 || da == 0) {
        uint16_t c = to565(r, g, b);
        p[0] = c & 0xFF;
        p[1] = c >> 8;
        p[2] = a;
        return;
    }

    uint16_t dc = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    uint8_t dr = ((dc >> 11) & 0x1F) * 255 / 31;
    uint8_t dg = ((dc >> 5)  & 0x3F) * 255 / 63;
    uint8_t db = ( dc        & 0x1F) * 255 / 31;

    uint16_t inv = 255 - a;
    uint8_t nr = (uint8_t)((r * a + dr * inv) / 255);
    uint8_t ng = (uint8_t)((g * a + dg * inv) / 255);
    uint8_t nb = (uint8_t)((b * a + db * inv) / 255);
    uint8_t na = (uint8_t)min(255, (int)a + ((int)da * inv) / 255);

    uint16_t nc = to565(nr, ng, nb);
    p[0] = nc & 0xFF;
    p[1] = nc >> 8;
    p[2] = na;
}

void CompanionRenderer::drawGlow(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t maxA) {
    int x0 = max(0, (int)(cx - rad));
    int x1 = min(SPRITE_SIZE - 1, (int)(cx + rad));
    int y0 = max(0, (int)(cy - rad));
    int y1 = min(SPRITE_SIZE - 1, (int)(cy + rad));
    for (int y = y0; y <= y1; ++y) {
        float dy = (y - cy) / rad;
        for (int x = x0; x <= x1; ++x) {
            float dx = (x - cx) / rad;
            float d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f) continue;
            float gval = (1.0f - sqrtf(d2));
            gval = gval * gval;
            blendPx(x, y, r, g, b, (uint8_t)(gval * maxA));
        }
    }
}

void CompanionRenderer::fillCircle(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    fillEllipse(cx, cy, rad, rad, r, g, b, a);
}

void CompanionRenderer::fillEllipse(float cx, float cy, float rx, float ry, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int x0 = max(0, (int)floorf(cx - rx - 1.5f));
    int x1 = min(SPRITE_SIZE - 1, (int)ceilf(cx + rx + 1.5f));
    int y0 = max(0, (int)floorf(cy - ry - 1.5f));
    int y1 = min(SPRITE_SIZE - 1, (int)ceilf(cy + ry + 1.5f));
    for (int y = y0; y <= y1; ++y) {
        float dy = (y + 0.5f - cy) / ry;
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f - cx) / rx;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= 0.96f) {
                blendPx(x, y, r, g, b, a);
            } else if (d < 1.04f) {
                float aa = (1.04f - d) / 0.08f;
                blendPx(x, y, r, g, b, (uint8_t)(a * aa));
            }
        }
    }
}

void CompanionRenderer::fillTriangle(float x0, float y0, float x1, float y1, float x2, float y2,
                                     uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int minX = max(0, (int)floorf(fminf(x0, fminf(x1, x2))));
    int maxX = min(SPRITE_SIZE - 1, (int)ceilf(fmaxf(x0, fmaxf(x1, x2))));
    int minY = max(0, (int)floorf(fminf(y0, fminf(y1, y2))));
    int maxY = min(SPRITE_SIZE - 1, (int)ceilf(fmaxf(y0, fmaxf(y1, y2))));

    auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
        return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
    };
    float area = edge(x0, y0, x1, y1, x2, y2);
    if (fabsf(area) < 0.001f) return;
    float sgn = (area > 0) ? 1.0f : -1.0f;

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = edge(x1, y1, x2, y2, px, py) * sgn;
            float w1 = edge(x2, y2, x0, y0, px, py) * sgn;
            float w2 = edge(x0, y0, x1, y1, px, py) * sgn;
            if (w0 >= 0 && w1 >= 0 && w2 >= 0) {
                blendPx(x, y, r, g, b, a);
            }
        }
    }
}

void CompanionRenderer::drawCapsule(float x0, float y0, float x1, float y1, float rad,
                                    uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int minX = max(0, (int)floorf(fminf(x0, x1) - rad - 1));
    int maxX = min(SPRITE_SIZE - 1, (int)ceilf(fmaxf(x0, x1) + rad + 1));
    int minY = max(0, (int)floorf(fminf(y0, y1) - rad - 1));
    int maxY = min(SPRITE_SIZE - 1, (int)ceilf(fmaxf(y0, y1) + rad + 1));
    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            float px = x + 0.5f - x0, py = y + 0.5f - y0;
            float t = (len2 > 0.001f) ? clampf((px * vx + py * vy) / len2, 0.0f, 1.0f) : 0.0f;
            float dx = px - t * vx, dy = py - t * vy;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < rad + 0.8f) {
                float aa = (d < rad - 0.5f) ? 1.0f : (rad + 0.8f - d) / 1.3f;
                blendPx(x, y, r, g, b, (uint8_t)(a * clampf(aa, 0.0f, 1.0f)));
            }
        }
    }
}

void CompanionRenderer::drawArc(float cx, float cy, float rx, float ry, float a0Deg, float a1Deg,
                                float thick, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const int steps = 10;
    float px = 0, py = 0;
    for (int i = 0; i <= steps; ++i) {
        float rad = (a0Deg + (a1Deg - a0Deg) * ((float)i / steps)) * 0.01745329f;
        float nx = cx + cosf(rad) * rx;
        float ny = cy + sinf(rad) * ry;
        if (i > 0) drawCapsule(px, py, nx, ny, thick * 0.5f, r, g, b, a);
        px = nx; py = ny;
    }
}

void CompanionRenderer::drawHeart(float cx, float cy, float size, uint8_t r, uint8_t g, uint8_t b) {
    int x0 = max(0, (int)(cx - size * 1.3f));
    int x1 = min(SPRITE_SIZE - 1, (int)(cx + size * 1.3f));
    int y0 = max(0, (int)(cy - size * 1.3f));
    int y1 = min(SPRITE_SIZE - 1, (int)(cy + size * 1.3f));
    for (int y = y0; y <= y1; ++y) {
        float py = -(y + 0.5f - cy) / size;
        for (int x = x0; x <= x1; ++x) {
            float px = (x + 0.5f - cx) / size;
            float u = px * px + py * py - 1.0f;
            float f = u * u * u - px * px * py * py * py;
            if (f <= 0.08f) {
                float aa = clampf((0.08f - f) / 0.14f, 0.0f, 1.0f);
                // Soft specular top-left shine
                float hi = (px < 0.0f && py > 0.1f) ? 35.0f : 0.0f;
                blendPx(x, y, (uint8_t)min(255.0f, r + hi), (uint8_t)min(255.0f, g + hi), (uint8_t)min(255.0f, b + hi), (uint8_t)(aa * 255));
            }
        }
    }
}

void CompanionRenderer::drawStar5(float cx, float cy, float outerR, float innerR, float rotRad,
                                  uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int x0 = max(0, (int)(cx - outerR - 2));
    int x1 = min(SPRITE_SIZE - 1, (int)(cx + outerR + 2));
    int y0 = max(0, (int)(cy - outerR - 2));
    int y1 = min(SPRITE_SIZE - 1, (int)(cy + outerR + 2));
    float mid = (outerR + innerR) * 0.5f;
    float amp = (outerR - innerR) * 0.5f;

    for (int y = y0; y <= y1; ++y) {
        float dy = y + 0.5f - cy;
        for (int x = x0; x <= x1; ++x) {
            float dx = x + 0.5f - cx;
            float dist = sqrtf(dx * dx + dy * dy);
            float ang = atan2f(dy, dx) + 1.570796f + rotRad;
            float rad = mid + amp * cosf(ang * 5.0f);
            if (dist < rad + 1.0f) {
                float aa = clampf((rad + 1.0f - dist) * 0.7f, 0.0f, 1.0f);
                // Soft 3D kawaii center highlight
                float dome = clampf(1.0f - dist / fmaxf(rad, 1.0f), 0.0f, 1.0f);
                uint8_t cr = (uint8_t)min(255.0f, r + dome * 32.0f);
                uint8_t cg = (uint8_t)min(255.0f, g + dome * 28.0f);
                uint8_t cb = (uint8_t)min(255.0f, b + dome * 50.0f);
                blendPx(x, y, cr, cg, cb, (uint8_t)(aa * a));
            }
        }
    }
}

void CompanionRenderer::drawMiniZzz(float x, float y, float s, uint8_t a) {
    drawCapsule(x, y, x + 10 * s, y, 1.6f * s, 190, 215, 255, a);
    drawCapsule(x + 10 * s, y, x, y + 11 * s, 1.6f * s, 190, 215, 255, a);
    drawCapsule(x, y + 11 * s, x + 10 * s, y + 11 * s, 1.6f * s, 190, 215, 255, a);
}

// =============================================================================
// 1. SHIBA PUPPY ("Mochi Shiba")
//    Idle: tail wag | Happy: bounce + sparkles | Petted: heart eyes | Sleepy: Zzz
// =============================================================================
void CompanionRenderer::drawShiba(CompanionMood mood, float t) {
    float cx = 90.0f;
    float bob = (mood == CompanionMood::HAPPY) ? -fabsf(sinf(t * 9.0f)) * 11.0f : sinf(t * 2.6f) * 3.0f;
    float cy = 96.0f + bob;

    // Soft warm golden outer glow
    drawGlow(cx, cy + 4, 84, 255, 185, 92, 95);

    // Wagging curled Shiba tail on right
    float wagSpeed = (mood == CompanionMood::HAPPY || mood == CompanionMood::PETTED) ? 14.0f : 6.0f;
    float wag = sinf(t * wagSpeed) * 11.0f;
    drawArc(cx + 46, cy + 28 + wag * 0.25f, 18, 18, -110 + wag, 80 + wag, 12.0f, 238, 166, 78, 255);
    fillCircle(cx + 55, cy + 16 + wag * 0.5f, 7.5f, 255, 240, 210);

    // Cozy chubby body
    fillEllipse(cx, cy + 40, 38, 26, 238, 166, 78);
    fillEllipse(cx, cy + 43, 24, 18, 255, 242, 218);

    // Pointed Shiba ears
    fillTriangle(cx - 46, cy - 16, cx - 38, cy - 58, cx - 10, cy - 36, 232, 156, 68);
    fillTriangle(cx + 46, cy - 16, cx + 38, cy - 58, cx + 10, cy - 36, 232, 156, 68);
    // Cream inner ears
    fillTriangle(cx - 40, cy - 22, cx - 35, cy - 48, cx - 17, cy - 34, 255, 236, 206);
    fillTriangle(cx + 40, cy - 22, cx + 35, cy - 48, cx + 17, cy - 34, 255, 236, 206);

    // Round fluffy Shiba head
    fillEllipse(cx, cy - 4, 52, 46, 244, 174, 86);
    // Cream cheeks + muzzle (classic Shiba mask)
    fillEllipse(cx - 22, cy + 12, 26, 22, 255, 244, 224);
    fillEllipse(cx + 22, cy + 12, 26, 22, 255, 244, 224);
    fillEllipse(cx, cy + 16, 24, 18, 255, 246, 228);

    // Cute cream Shiba eyebrows
    fillEllipse(cx - 17, cy - 22, 6.5f, 4.0f, 255, 242, 215);
    fillEllipse(cx + 17, cy - 22, 6.5f, 4.0f, 255, 242, 215);

    // Rosy cheeks
    uint8_t blushA = (mood == CompanionMood::PETTED || mood == CompanionMood::HAPPY) ? 145 : 85;
    fillEllipse(cx - 32, cy + 10, 10, 6.5f, 255, 130, 145, blushA);
    fillEllipse(cx + 32, cy + 10, 10, 6.5f, 255, 130, 145, blushA);

    // Eyes by mood
    bool blink = (fmodf(t, 3.8f) > 3.65f);
    if (mood == CompanionMood::PETTED) {
        // Glossy heart eyes!
        float hs = 9.0f + 1.2f * sinf(t * 7.0f);
        drawHeart(cx - 19, cy - 6, hs, 255, 82, 110);
        drawHeart(cx + 19, cy - 6, hs, 255, 82, 110);
    } else if (mood == CompanionMood::SLEEPY || blink) {
        drawArc(cx - 19, cy - 6, 9, 6, 20, 160, 3.8f, 65, 42, 34, 245);
        drawArc(cx + 19, cy - 6, 9, 6, 20, 160, 3.8f, 65, 42, 34, 245);
    } else if (mood == CompanionMood::HAPPY) {
        drawArc(cx - 19, cy - 2, 10, 8, 200, 340, 4.2f, 58, 36, 28, 255);
        drawArc(cx + 19, cy - 2, 10, 8, 200, 340, 4.2f, 58, 36, 28, 255);
    } else {
        // Glossy kawaii dark eyes + catchlights
        fillCircle(cx - 19, cy - 6, 7.2f, 48, 30, 26);
        fillCircle(cx + 19, cy - 6, 7.2f, 48, 30, 26);
        fillCircle(cx - 21.5f, cy - 8.5f, 2.6f, 255, 255, 255);
        fillCircle(cx + 16.5f, cy - 8.5f, 2.6f, 255, 255, 255);
    }

    // Little dark nose & "w" smile
    fillEllipse(cx, cy + 5, 6.0f, 4.2f, 58, 36, 30);
    drawArc(cx - 6, cy + 12, 6, 5, 15, 165, 3.0f, 75, 46, 38, 245);
    drawArc(cx + 6, cy + 12, 6, 5, 15, 165, 3.0f, 75, 46, 38, 245);

    // Extra happy sparkles or sleepy Zzz
    if (mood == CompanionMood::HAPPY) {
        drawStar5(cx - 56, cy - 42, 10, 4, t * 2.0f, 255, 230, 115, 240);
        drawStar5(cx + 58, cy - 34, 8, 3, -t * 2.5f, 255, 175, 215, 230);
    } else if (mood == CompanionMood::SLEEPY) {
        float drift = fmodf(t * 14.0f, 24.0f);
        drawMiniZzz(cx + 42, cy - 36 - drift, 0.9f, (uint8_t)(220 - drift * 6));
    }
}

// =============================================================================
// 2. CALICO / TABBY CAT ("Yuzu Calico")
//    Idle: blink/knead | Happy: batting at a star | Petted: happy eyes | Sleepy: purr + Zzz
// =============================================================================
void CompanionRenderer::drawCat(CompanionMood mood, float t) {
    float cx = 90.0f;
    float bob = (mood == CompanionMood::HAPPY) ? -fabsf(sinf(t * 8.0f)) * 8.0f : sinf(t * 2.2f) * 2.5f;
    float cy = 96.0f + bob;

    // Soft pastel lavender-pink outer glow
    drawGlow(cx, cy + 4, 84, 255, 154, 198, 95);

    // Gently swaying calico tail
    float tailSway = sinf(t * 3.0f) * 8.0f;
    drawArc(cx + 44, cy + 32, 22, 16, -60 + tailSway, 100 + tailSway, 9.0f, 82, 74, 96, 255);

    // Cozy cream kitty body
    fillEllipse(cx, cy + 40, 36, 26, 255, 247, 238);

    // Pointed kitty ears (left caramel calico, right soft charcoal calico)
    fillTriangle(cx - 46, cy - 12, cx - 42, cy - 58, cx - 10, cy - 34, 236, 158, 86);
    fillTriangle(cx + 46, cy - 12, cx + 42, cy - 58, cx + 10, cy - 34, 78, 72, 94);
    // Soft pink inner ears
    fillTriangle(cx - 40, cy - 18, cx - 37, cy - 46, cx - 18, cy - 32, 255, 185, 200);
    fillTriangle(cx + 40, cy - 18, cx + 37, cy - 46, cx + 18, cy - 32, 255, 185, 200);

    // Round cream kitty head
    fillEllipse(cx, cy - 4, 51, 44, 255, 248, 240);
    // Calico forehead patches
    fillEllipse(cx - 22, cy - 30, 18, 13, 236, 158, 86, 235);
    fillEllipse(cx + 24, cy - 28, 16, 12, 82, 74, 98, 225);

    // Cute whiskers
    drawCapsule(cx - 40, cy + 4, cx - 58, cy + 1, 1.4f, 150, 140, 155, 210);
    drawCapsule(cx - 40, cy + 11, cx - 56, cy + 14, 1.4f, 150, 140, 155, 210);
    drawCapsule(cx + 40, cy + 4, cx + 58, cy + 1, 1.4f, 150, 140, 155, 210);
    drawCapsule(cx + 40, cy + 11, cx + 56, cy + 14, 1.4f, 150, 140, 155, 210);

    // Rosy cheeks
    fillEllipse(cx - 30, cy + 10, 9.5f, 6.0f, 255, 142, 168, (mood == CompanionMood::PETTED) ? 155 : 95);
    fillEllipse(cx + 30, cy + 10, 9.5f, 6.0f, 255, 142, 168, (mood == CompanionMood::PETTED) ? 155 : 95);

    // Eyes by mood
    bool blink = (fmodf(t, 3.4f) > 3.25f);
    if (mood == CompanionMood::PETTED) {
        drawArc(cx - 19, cy - 2, 10, 8, 200, 340, 4.0f, 68, 52, 62, 255);
        drawArc(cx + 19, cy - 2, 10, 8, 200, 340, 4.0f, 68, 52, 62, 255);
    } else if (mood == CompanionMood::SLEEPY || blink) {
        drawArc(cx - 19, cy - 6, 9, 5, 20, 160, 3.6f, 68, 52, 62, 240);
        drawArc(cx + 19, cy - 6, 9, 5, 20, 160, 3.6f, 68, 52, 62, 240);
    } else {
        fillCircle(cx - 19, cy - 6, 7.5f, 52, 42, 56);
        fillCircle(cx + 19, cy - 6, 7.5f, 52, 42, 56);
        fillCircle(cx - 21.5f, cy - 8.5f, 2.8f, 255, 255, 255);
        fillCircle(cx + 16.5f, cy - 8.5f, 2.8f, 255, 255, 255);
    }

    // Pink triangle nose + tiny cat mouth
    fillTriangle(cx - 4.5f, cy + 3, cx + 4.5f, cy + 3, cx, cy + 8, 255, 130, 160);
    drawArc(cx - 5, cy + 11, 5, 4.5f, 15, 165, 2.6f, 82, 64, 72, 240);
    drawArc(cx + 5, cy + 11, 5, 4.5f, 15, 165, 2.6f, 82, 64, 72, 240);

    // Front paws: kneading in IDLE, batting at a glowing star in HAPPY!
    if (mood == CompanionMood::HAPPY) {
        float bat = sinf(t * 14.0f) * 10.0f;
        fillEllipse(cx - 18, cy + 44, 10, 8, 255, 244, 232);
        // Raised batting paw + dangling golden star!
        drawCapsule(cx + 22, cy + 34, cx + 44, cy + 4 + bat, 8.5f, 255, 244, 232, 255);
        drawStar5(cx + 56, cy - 12 - bat * 0.6f, 13, 5.5f, t * 3.0f, 255, 222, 95, 255);
    } else {
        float kneadL = (mood == CompanionMood::SLEEPY) ? 0.0f : sinf(t * 4.5f) * 3.5f;
        float kneadR = (mood == CompanionMood::SLEEPY) ? 0.0f : -kneadL;
        fillEllipse(cx - 18, cy + 46 + kneadL, 10, 7.5f, 255, 238, 225);
        fillEllipse(cx + 18, cy + 46 + kneadR, 10, 7.5f, 255, 238, 225);
    }

    if (mood == CompanionMood::SLEEPY) {
        float drift = fmodf(t * 12.0f, 26.0f);
        drawMiniZzz(cx + 38, cy - 34 - drift, 0.85f, (uint8_t)(230 - drift * 6));
        drawMiniZzz(cx + 52, cy - 52 - drift * 0.7f, 0.65f, (uint8_t)(190 - drift * 5));
    }
}

// =============================================================================
// 3. LUCKY STAR SPIRIT ("Lumi Star")
//    Idle: soft twinkle | Happy: shooting star arc | Petted: happy glow | Sleepy: dreamy
// =============================================================================
void CompanionRenderer::drawStarSpirit(CompanionMood mood, float t) {
    float cx = 90.0f;
    float bob = sinf(t * 2.8f) * 6.0f;
    float cy = 92.0f + bob;

    // Soft cyan-gold celestial halo
    drawGlow(cx, cy, 86, 139, 228, 255, 85);
    drawGlow(cx, cy, 66, 255, 214, 107, 110);

    // Shooting star arc behind the spirit during HAPPY!
    if (mood == CompanionMood::HAPPY) {
        float prog = fmodf(t * 1.4f, 1.0f);
        float sx = 24.0f + prog * 132.0f;
        float sy = 44.0f - sinf(prog * 3.14159f) * 26.0f;
        drawCapsule(sx - 28, sy + 10, sx, sy, 3.0f, 255, 240, 165, 190);
        drawStar5(sx, sy, 11, 4.5f, t * 5.0f, 255, 255, 220, 255);
    }

    // Puffy kawaii 5-point golden star body
    float rot = sinf(t * 1.8f) * 0.12f;
    float pulse = (mood == CompanionMood::HAPPY) ? (1.0f + 0.06f * sinf(t * 10.0f)) : 1.0f;
    drawStar5(cx, cy, 62.0f * pulse, 36.0f * pulse, rot, 255, 212, 82, 255);

    // Rosy cheeks
    fillEllipse(cx - 21, cy + 9, 8.5f, 5.5f, 255, 128, 155, (mood == CompanionMood::PETTED) ? 160 : 105);
    fillEllipse(cx + 21, cy + 9, 8.5f, 5.5f, 255, 128, 155, (mood == CompanionMood::PETTED) ? 160 : 105);

    // Eyes by mood
    bool blink = (fmodf(t, 4.0f) > 3.85f);
    if (mood == CompanionMood::PETTED || mood == CompanionMood::HAPPY) {
        drawArc(cx - 14, cy + 1, 8, 6.5f, 200, 340, 3.8f, 72, 46, 28, 255);
        drawArc(cx + 14, cy + 1, 8, 6.5f, 200, 340, 3.8f, 72, 46, 28, 255);
    } else if (mood == CompanionMood::SLEEPY || blink) {
        drawArc(cx - 14, cy - 2, 7.5f, 4.5f, 20, 160, 3.4f, 72, 46, 28, 235);
        drawArc(cx + 14, cy - 2, 7.5f, 4.5f, 20, 160, 3.4f, 72, 46, 28, 235);
    } else {
        fillCircle(cx - 14, cy - 3, 6.2f, 58, 36, 24);
        fillCircle(cx + 14, cy - 3, 6.2f, 58, 36, 24);
        fillCircle(cx - 16.0f, cy - 5.2f, 2.3f, 255, 255, 255);
        fillCircle(cx + 12.0f, cy - 5.2f, 2.3f, 255, 255, 255);
    }

    // Sweet smile
    drawArc(cx, cy + 8, 8, 6, 20, 160, 3.0f, 92, 52, 32, 245);

    // Orbiting tiny ambient sparkles
    float a1 = t * 1.6f;
    drawStar5(cx + cosf(a1) * 66, cy + sinf(a1) * 58, 7.5f, 3.0f, t * 2.0f, 155, 235, 255, 225);
    drawStar5(cx + cosf(a1 + 3.14f) * 64, cy + sinf(a1 + 3.14f) * 54, 6.5f, 2.6f, -t * 2.0f, 255, 190, 230, 220);

    if (mood == CompanionMood::SLEEPY) {
        float drift = fmodf(t * 11.0f, 22.0f);
        drawMiniZzz(cx + 40, cy - 38 - drift, 0.8f, (uint8_t)(220 - drift * 7));
    }
}

void CompanionRenderer::renderFrame(CompanionType type, CompanionMood mood, float timeSec) {
    if (!buf_) return;
    clearBuf();
    switch (type) {
        case CompanionType::SHIBA_PUPPY: drawShiba(mood, timeSec); break;
        case CompanionType::CALICO_CAT:  drawCat(mood, timeSec); break;
        case CompanionType::STAR_SPIRIT: drawStarSpirit(mood, timeSec); break;
        default: drawShiba(mood, timeSec); break;
    }
}
