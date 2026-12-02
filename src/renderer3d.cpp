#include "renderer3d.h"
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

// Fast inline RGB565 alpha blending (0..255)
static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t a) {
    if (a == 0) return dst;
    if (a >= 252) return src;
    uint32_t alpha = (a + 4) >> 3; // 0..32
    uint32_t s = (src | ((uint32_t)src << 16)) & 0x07E0F81F;
    uint32_t d = (dst | ((uint32_t)dst << 16)) & 0x07E0F81F;
    uint32_t r = ((((s - d) * alpha) >> 5) + d) & 0x07E0F81F;
    return (uint16_t)(r | (r >> 16));
}

// Fast inline RGB565 additive blending with tint & intensity
static inline uint16_t add565(uint16_t dst, uint16_t tint, uint8_t a) {
    if (a == 0) return dst;
    int dr = (dst >> 11) & 0x1F;
    int dg = (dst >> 5)  & 0x3F;
    int db =  dst        & 0x1F;

    int tr = (((tint >> 11) & 0x1F) * a) >> 8;
    int tg = (((tint >> 5)  & 0x3F) * a) >> 8;
    int tb = (( tint        & 0x1F) * a) >> 8;

    int rr = dr + tr; if (rr > 31) rr = 31;
    int rg = dg + tg; if (rg > 63) rg = 63;
    int rb = db + tb; if (rb > 31) rb = 31;
    return (uint16_t)((rr << 11) | (rg << 5) | rb);
}

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float smoothstep(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static void* allocPsram(size_t bytes) {
    void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = malloc(bytes);
    return p;
}

bool Renderer3D::begin() {
    uint32_t t0 = millis();
    bakeCharmBody();
    bakeHeartSprite();
    bakeStarSprite();
    bakeEyeWhiteSprite();
    bakeAuraSprite();
    bakeSparkleSprite();
    Serial.printf("[GFX] 3D clay sprites baked in %lu ms\n", (unsigned long)(millis() - t0));
    return bodySp_.rgb != nullptr;
}

void Renderer3D::clear(uint16_t* fb) {
    memset(fb, 0, LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t));
}

// =============================================================================
// Procedural 3D Clay/Phong Sprite Baking (runs once at boot into PSRAM)
// =============================================================================

void Renderer3D::bakeCharmBody() {
    const int S = 168;
    bodySp_.w = S;
    bodySp_.h = S;
    bodySp_.rgb   = (uint16_t*)allocPsram(S * S * sizeof(uint16_t));
    bodySp_.alpha = (uint8_t*)allocPsram(S * S);

    const float half = S * 0.5f;
    const float rad  = S * 0.485f;

    // Key light (soft top-left studio light)
    const float lx = -0.38f, ly = -0.50f, lz = 0.777f;
    // Half-vector for glossy clay specular
    float hx = lx, hy = ly, hz = lz + 1.0f;
    float hl = sqrtf(hx * hx + hy * hy + hz * hz);
    hx /= hl; hy /= hl; hz /= hl;

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = (x + 0.5f - half) / rad;
            float dy = (y + 0.5f - half) / rad;
            float d2 = dx * dx + dy * dy;
            int idx = y * S + x;

            if (d2 >= 1.03f) {
                bodySp_.rgb[idx] = 0;
                bodySp_.alpha[idx] = 0;
                continue;
            }

            float d = sqrtf(d2);
            float aa = 1.0f - smoothstep(0.975f, 1.015f, d);
            float nz = sqrtf(fmaxf(0.0f, 1.0f - clampf(d2, 0.0f, 0.999f)));
            float nx = dx, ny = dy;

            // Soft wrap-around clay diffuse lighting
            float ndl = clampf((nx * lx + ny * ly + nz * lz) * 0.65f + 0.42f, 0.0f, 1.0f);
            // Warm subsurface amber rim light on bottom-right
            float rim = powf(1.0f - nz, 2.3f);
            float bottomGlow = clampf((dy + 0.35f) * 0.85f, 0.0f, 1.0f);
            // Soft glossy clay specular highlight at top-left
            float ndh = clampf(nx * hx + ny * hy + nz * hz, 0.0f, 1.0f);
            float spec = powf(ndh, 20.0f) * 0.42f + powf(ndh, 5.0f) * 0.14f;

            // Base palette matching the warm 3D clay emoji:
            // Lit: #FFE878 -> Mid: #FFC636 -> Shadow: #F08A20
            float r = 240.0f + ndl * 15.0f + spec * 255.0f;
            float g = 132.0f + ndl * 102.0f - bottomGlow * rim * 38.0f + spec * 235.0f;
            float b = 26.0f  + ndl * 76.0f  - bottomGlow * rim * 18.0f + spec * 185.0f;

            // Subtle top-rim bounce light for extra 3D pop on black AMOLED
            float topRim = rim * clampf(-dy * 0.9f + 0.2f, 0.0f, 1.0f) * 55.0f;
            r += topRim;
            g += topRim * 0.9f;
            b += topRim * 0.55f;

            uint8_t cr = (uint8_t)clampf(r, 0.0f, 255.0f);
            uint8_t cg = (uint8_t)clampf(g, 0.0f, 255.0f);
            uint8_t cb = (uint8_t)clampf(b, 0.0f, 255.0f);

            bodySp_.rgb[idx] = rgb565(cr, cg, cb);
            bodySp_.alpha[idx] = (uint8_t)(aa * 255.0f);
        }
    }
}

void Renderer3D::bakeHeartSprite() {
    const int S = 52;
    heartSp_.w = S;
    heartSp_.h = S;
    heartSp_.rgb   = (uint16_t*)allocPsram(S * S * sizeof(uint16_t));
    heartSp_.alpha = (uint8_t*)allocPsram(S * S);

    const float half = S * 0.5f;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            // Map into heart coordinate space (y flipped so lobes are at top)
            float px = (x + 0.5f - half) / (S * 0.36f);
            float py = -(y + 0.5f - half - 2.0f) / (S * 0.36f);

            float a = px * px + py * py - 1.0f;
            float f = a * a * a - px * px * py * py * py;
            int idx = y * S + x;

            if (f > 0.14f) {
                heartSp_.rgb[idx] = 0;
                heartSp_.alpha[idx] = 0;
                continue;
            }

            // Anti-aliased edge
            float aa = 1.0f - smoothstep(-0.04f, 0.12f, f);
            // Puffy 3D clay height from inside distance
            float depth = clampf(-f * 0.85f, 0.0f, 1.0f);
            float dome = sqrtf(depth);

            // Approximate glossy 3D shading
            float light = clampf(0.45f + dome * 0.55f - px * 0.22f + py * 0.25f, 0.0f, 1.0f);
            float spec = powf(clampf(dome - px * 0.35f + py * 0.38f, 0.0f, 1.0f), 10.0f) * 0.65f;

            // Glossy coral-red heart (#FF4A26 -> #FF7E55 highlight)
            uint8_t r = (uint8_t)clampf(215.0f + light * 40.0f + spec * 180.0f, 0, 255);
            uint8_t g = (uint8_t)clampf(42.0f  + light * 58.0f + spec * 170.0f, 0, 255);
            uint8_t b = (uint8_t)clampf(22.0f  + light * 28.0f + spec * 150.0f, 0, 255);

            heartSp_.rgb[idx] = rgb565(r, g, b);
            heartSp_.alpha[idx] = (uint8_t)(aa * 255.0f);
        }
    }
}

void Renderer3D::bakeStarSprite() {
    const int S = 52;
    starSp_.w = S;
    starSp_.h = S;
    starSp_.rgb   = (uint16_t*)allocPsram(S * S * sizeof(uint16_t));
    starSp_.alpha = (uint8_t*)allocPsram(S * S);

    const float half = S * 0.5f;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = (x + 0.5f - half) / (S * 0.45f);
            float dy = (y + 0.5f - half) / (S * 0.45f);
            float r = sqrtf(dx * dx + dy * dy);
            float ang = atan2f(dy, dx) + 1.5707963f; // point up
            float starR = 0.62f + 0.38f * cosf(ang * 5.0f);
            float d = r - starR;
            int idx = y * S + x;

            if (d > 0.08f) {
                starSp_.rgb[idx] = 0;
                starSp_.alpha[idx] = 0;
                continue;
            }
            float aa = 1.0f - smoothstep(-0.04f, 0.07f, d);
            float dome = clampf(1.0f - r / fmaxf(starR, 0.1f), 0.0f, 1.0f);
            float spec = powf(clampf(dome - dx * 0.3f - dy * 0.3f, 0.0f, 1.0f), 4.0f);

            uint8_t cr = (uint8_t)clampf(245.0f + spec * 10.0f, 0, 255);
            uint8_t cg = (uint8_t)clampf(188.0f + dome * 45.0f + spec * 45.0f, 0, 255);
            uint8_t cb = (uint8_t)clampf(30.0f  + dome * 75.0f + spec * 150.0f, 0, 255);

            starSp_.rgb[idx] = rgb565(cr, cg, cb);
            starSp_.alpha[idx] = (uint8_t)(aa * 255.0f);
        }
    }
}

void Renderer3D::bakeEyeWhiteSprite() {
    const int S = 54;
    eyeSp_.w = S;
    eyeSp_.h = S;
    eyeSp_.rgb   = (uint16_t*)allocPsram(S * S * sizeof(uint16_t));
    eyeSp_.alpha = (uint8_t*)allocPsram(S * S);

    const float half = S * 0.5f;
    const float rad  = S * 0.47f;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = (x + 0.5f - half) / rad;
            float dy = (y + 0.5f - half) / rad;
            float d2 = dx * dx + dy * dy;
            int idx = y * S + x;
            if (d2 >= 1.05f) {
                eyeSp_.rgb[idx] = 0;
                eyeSp_.alpha[idx] = 0;
                continue;
            }
            float d = sqrtf(d2);
            float aa = 1.0f - smoothstep(0.94f, 1.02f, d);
            float nz = sqrtf(fmaxf(0.0f, 1.0f - clampf(d2, 0.0f, 0.999f)));
            // Soft porcelain white sclera with subtle warm-pink ambient occlusion at bottom
            float shade = 0.78f + 0.22f * nz - dy * 0.07f;
            uint8_t r = (uint8_t)clampf(255.0f * shade, 0, 255);
            uint8_t g = (uint8_t)clampf(246.0f * shade, 0, 255);
            uint8_t b = (uint8_t)clampf(246.0f * shade, 0, 255);
            eyeSp_.rgb[idx] = rgb565(r, g, b);
            eyeSp_.alpha[idx] = (uint8_t)(aa * 255.0f);
        }
    }
}

void Renderer3D::bakeAuraSprite() {
    const int S = auraSize_;
    auraMask_ = (uint8_t*)allocPsram(S * S);
    const float half = S * 0.5f;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = (x + 0.5f - half) / half;
            float dy = (y + 0.5f - half) / half;
            float d = sqrtf(dx * dx + dy * dy);
            float glow = powf(clampf(1.0f - d, 0.0f, 1.0f), 2.4f);
            auraMask_[y * S + x] = (uint8_t)(glow * 255.0f);
        }
    }
}

void Renderer3D::bakeSparkleSprite() {
    const int S = sparkleSize_;
    sparkleMask_ = (uint8_t*)allocPsram(S * S);
    const float half = S * 0.5f;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = fabsf((x + 0.5f - half) / half);
            float dy = fabsf((y + 0.5f - half) / half);
            float d  = sqrtf(dx * dx + dy * dy);
            // Crisp 4-point star + soft radial core
            float cross = expf(-dx * 8.5f) * expf(-dy * 2.1f) + expf(-dy * 8.5f) * expf(-dx * 2.1f);
            float core  = powf(clampf(1.0f - d * 1.35f, 0.0f, 1.0f), 2.5f) * 0.85f;
            float v = clampf(cross * 0.85f + core, 0.0f, 1.0f);
            sparkleMask_[y * S + x] = (uint8_t)(v * 255.0f);
        }
    }
}

// =============================================================================
// Fast Blitters & Primitives
// =============================================================================

void Renderer3D::blitSpriteScaled(uint16_t* fb, const SpriteRGBA& sp, float cx, float cy,
                                  float scaleX, float scaleY, uint8_t globalAlpha) {
    if (!sp.rgb || scaleX <= 0.02f || scaleY <= 0.02f) return;

    int dstW = (int)(sp.w * scaleX);
    int dstH = (int)(sp.h * scaleY);
    int x0 = (int)(cx - dstW * 0.5f);
    int y0 = (int)(cy - dstH * 0.5f);

    int sx0 = max(0, x0);
    int sy0 = max(0, y0);
    int sx1 = min(LCD_WIDTH, x0 + dstW);
    int sy1 = min(LCD_HEIGHT, y0 + dstH);

    // Fixed-point 16.16 stepping for blazing speed
    int32_t stepX = (int32_t)(((int64_t)sp.w << 16) / max(1, dstW));
    int32_t stepY = (int32_t)(((int64_t)sp.h << 16) / max(1, dstH));

    int32_t vFixed = (sy0 - y0) * stepY;
    for (int y = sy0; y < sy1; ++y) {
        int sy = vFixed >> 16;
        if (sy >= sp.h) sy = sp.h - 1;
        const uint16_t* srcRow = sp.rgb + sy * sp.w;
        const uint8_t*  alpRow = sp.alpha + sy * sp.w;
        uint16_t* dstRow = fb + y * LCD_WIDTH;

        int32_t uFixed = (sx0 - x0) * stepX;
        for (int x = sx0; x < sx1; ++x) {
            int sx = uFixed >> 16;
            uint8_t a = alpRow[sx];
            if (a) {
                if (globalAlpha < 255) a = (uint8_t)((a * globalAlpha) >> 8);
                dstRow[x] = blend565(dstRow[x], srcRow[sx], a);
            }
            uFixed += stepX;
        }
        vFixed += stepY;
    }
}

void Renderer3D::blitSpriteTintedAdd(uint16_t* fb, const uint8_t* mask, int sw, int sh,
                                     float cx, float cy, float scale, uint16_t color, uint8_t alpha) {
    if (!mask || scale <= 0.05f || alpha == 0) return;

    int dstW = (int)(sw * scale);
    int dstH = (int)(sh * scale);
    int x0 = (int)(cx - dstW * 0.5f);
    int y0 = (int)(cy - dstH * 0.5f);

    int sx0 = max(0, x0);
    int sy0 = max(0, y0);
    int sx1 = min(LCD_WIDTH, x0 + dstW);
    int sy1 = min(LCD_HEIGHT, y0 + dstH);

    int32_t stepX = (int32_t)(((int64_t)sw << 16) / max(1, dstW));
    int32_t stepY = (int32_t)(((int64_t)sh << 16) / max(1, dstH));

    int32_t vFixed = (sy0 - y0) * stepY;
    for (int y = sy0; y < sy1; ++y) {
        int sy = vFixed >> 16;
        if (sy >= sh) sy = sh - 1;
        const uint8_t* mRow = mask + sy * sw;
        uint16_t* dstRow = fb + y * LCD_WIDTH;

        int32_t uFixed = (sx0 - x0) * stepX;
        for (int x = sx0; x < sx1; ++x) {
            uint8_t m = mRow[uFixed >> 16];
            if (m > 2) {
                uint8_t a = (uint8_t)((m * alpha) >> 8);
                dstRow[x] = add565(dstRow[x], color, a);
            }
            uFixed += stepX;
        }
        vFixed += stepY;
    }
}

void Renderer3D::drawAura(uint16_t* fb, int cx, int cy, uint16_t tintColor, uint8_t intensity) {
    blitSpriteTintedAdd(fb, auraMask_, auraSize_, auraSize_, (float)cx, (float)cy, 1.35f, tintColor, intensity);
}

void Renderer3D::drawSparkle(uint16_t* fb, float cx, float cy, float scale, uint16_t color, uint8_t alpha) {
    blitSpriteTintedAdd(fb, sparkleMask_, sparkleSize_, sparkleSize_, cx, cy, scale, color, alpha);
}

void Renderer3D::drawFilledCircleAA(uint16_t* fb, float cx, float cy, float r, uint16_t color, uint8_t alpha) {
    int x0 = max(0, (int)floorf(cx - r - 1.5f));
    int y0 = max(0, (int)floorf(cy - r - 1.5f));
    int x1 = min(LCD_WIDTH - 1, (int)ceilf(cx + r + 1.5f));
    int y1 = min(LCD_HEIGHT - 1, (int)ceilf(cy + r + 1.5f));
    float rOut = r + 0.8f;
    float rIn  = r - 0.8f;

    for (int y = y0; y <= y1; ++y) {
        float dy = (y + 0.5f) - cy;
        uint16_t* row = fb + y * LCD_WIDTH;
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - cx;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= rIn) {
                row[x] = blend565(row[x], color, alpha);
            } else if (d < rOut) {
                uint8_t a = (uint8_t)((1.0f - (d - rIn) / (rOut - rIn)) * alpha);
                row[x] = blend565(row[x], color, a);
            }
        }
    }
}

void Renderer3D::drawRoundedCapsule(uint16_t* fb, float x0, float y0, float x1, float y1,
                                    float r, uint16_t color, uint8_t alpha) {
    int minX = max(0, (int)floorf(fminf(x0, x1) - r - 1));
    int maxX = min(LCD_WIDTH - 1, (int)ceilf(fmaxf(x0, x1) + r + 1));
    int minY = max(0, (int)floorf(fminf(y0, y1) - r - 1));
    int maxY = min(LCD_HEIGHT - 1, (int)ceilf(fmaxf(y0, y1) + r + 1));

    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;

    for (int y = minY; y <= maxY; ++y) {
        uint16_t* row = fb + y * LCD_WIDTH;
        for (int x = minX; x <= maxX; ++x) {
            float px = x + 0.5f - x0;
            float py = y + 0.5f - y0;
            float t = (len2 > 0.001f) ? clampf((px * vx + py * vy) / len2, 0.0f, 1.0f) : 0.0f;
            float dx = px - t * vx;
            float dy = py - t * vy;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < r + 0.75f) {
                float aa = (d < r - 0.75f) ? 1.0f : (r + 0.75f - d) / 1.5f;
                row[x] = blend565(row[x], color, (uint8_t)(aa * alpha));
            }
        }
    }
}

void Renderer3D::drawThickArc(uint16_t* fb, float cx, float cy, float rx, float ry,
                              float startDeg, float endDeg, float thickness, uint16_t color, uint8_t alpha) {
    const int steps = 14;
    float prevX = 0, prevY = 0;
    for (int i = 0; i <= steps; ++i) {
        float deg = startDeg + (endDeg - startDeg) * ((float)i / steps);
        float rad = deg * 0.01745329f;
        float px = cx + cosf(rad) * rx;
        float py = cy + sinf(rad) * ry;
        if (i > 0) {
            drawRoundedCapsule(fb, prevX, prevY, px, py, thickness * 0.5f, color, alpha);
        }
        prevX = px;
        prevY = py;
    }
}

// =============================================================================
// Modern Glassmorphic Card (frosted fill + top sheen + specular 1px rim)
// =============================================================================

void Renderer3D::drawGlassCard(uint16_t* fb, int x, int y, int w, int h, int radius,
                               uint16_t tintColor, uint8_t fillAlpha, uint8_t borderAlpha) {
    int x0 = max(0, x);
    int y0 = max(0, y);
    int x1 = min(LCD_WIDTH, x + w);
    int y1 = min(LCD_HEIGHT, y + h);

    float halfW = w * 0.5f;
    float halfH = h * 0.5f;
    float cx = x + halfW;
    float cy = y + halfH;
    float r  = (float)min(radius, min(w, h) / 2);

    const uint16_t white = rgb565(255, 255, 255);

    for (int py = y0; py < y1; ++py) {
        uint16_t* row = fb + py * LCD_WIDTH;
        float relY = (py - y) / (float)max(1, h);
        // Subtle frosted glass top sheen (brighter near top edge)
        int topSheen = (relY < 0.35f) ? (int)((1.0f - relY / 0.35f) * 26.0f) : 0;

        for (int px = x0; px < x1; ++px) {
            // Rounded rectangle SDF
            float qx = fabsf((px + 0.5f) - cx) - (halfW - r);
            float qy = fabsf((py + 0.5f) - cy) - (halfH - r);
            float ox = fmaxf(qx, 0.0f);
            float oy = fmaxf(qy, 0.0f);
            float dist = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - r;

            if (dist > 0.75f) continue;

            uint16_t c = row[px];
            // Frosted translucent tint fill
            c = blend565(c, tintColor, fillAlpha);
            if (topSheen > 0) {
                c = add565(c, white, (uint8_t)topSheen);
            }

            // Specular glass rim highlight (stronger at top-left, softer at bottom-right)
            if (dist > -1.6f) {
                float edgeAA = clampf(1.0f - fabsf(dist + 0.4f) / 1.2f, 0.0f, 1.0f);
                float relX = (px - x) / (float)max(1, w);
                float rimLight = clampf(1.15f - (relX * 0.45f + relY * 0.65f), 0.22f, 1.0f);
                uint8_t ba = (uint8_t)(edgeAA * rimLight * borderAlpha);
                c = add565(c, white, ba);
            }
            row[px] = c;
        }
    }
}

// =============================================================================
// 3D Cute Glossy Charm Face Composer
// =============================================================================

void Renderer3D::drawCharm3D(uint16_t* fb, float cx, float cy,
                             float scaleX, float scaleY,
                             float lookX, float lookY,
                             CharmExpression expr, float animTimeSec, float blinkAmount) {
    // 1. Base 3D clay golden sphere
    blitSpriteScaled(fb, bodySp_, cx, cy, scaleX, scaleY);

    // Subtle rosy cheeks (extra warm when giggling or startled)
    uint8_t blushAlpha = (expr == CharmExpression::GIGGLE) ? 130 :
                         (expr == CharmExpression::STARTLED) ? 95 : 55;
    uint16_t blushCol = rgb565(255, 115, 110);
    drawFilledCircleAA(fb, cx - 44 * scaleX, cy + 16 * scaleY, 14 * scaleX, blushCol, blushAlpha);
    drawFilledCircleAA(fb, cx + 44 * scaleX, cy + 16 * scaleY, 14 * scaleX, blushCol, blushAlpha);

    // Eye anchors (shift slightly with lookX/lookY for real 3D parallax!)
    float exOff = 33.0f * scaleX;
    float eyOff = -16.0f * scaleY;
    float lx = cx - exOff + lookX * 7.5f * scaleX;
    float rx = cx + exOff + lookX * 7.5f * scaleX;
    float ey = cy + eyOff + lookY * 6.0f * scaleY;

    const uint16_t lashCol  = rgb565(58, 36, 32);
    const uint16_t pupilCol = rgb565(42, 26, 22);
    const uint16_t mouthDark = rgb565(130, 38, 28);
    const uint16_t tongueCol = rgb565(245, 108, 118);
    const uint16_t tongueHi  = rgb565(255, 175, 180);

    // 2. Eyes by expression
    if (expr == CharmExpression::GIGGLE) {
        // Cute happy ^ ^ squinting eyes
        drawThickArc(fb, lx, ey + 6 * scaleY, 18 * scaleX, 14 * scaleY, 200, 340, 6.5f * scaleX, lashCol, 255);
        drawThickArc(fb, rx, ey + 6 * scaleY, 18 * scaleX, 14 * scaleY, 200, 340, 6.5f * scaleX, lashCol, 255);
    } else if (expr == CharmExpression::SLEEPY) {
        // Cozy half-closed peaceful curves
        drawThickArc(fb, lx, ey + 2 * scaleY, 17 * scaleX, 10 * scaleY, 15, 165, 5.5f * scaleX, lashCol, 240);
        drawThickArc(fb, rx, ey + 2 * scaleY, 17 * scaleX, 10 * scaleY, 15, 165, 5.5f * scaleX, lashCol, 240);
    } else {
        // Glossy 3D porcelain white eyes (squash vertically during blink)
        float eyeSquashY = scaleY * (1.0f - blinkAmount * 0.85f);
        blitSpriteScaled(fb, eyeSp_, lx, ey, scaleX * 0.96f, eyeSquashY * 0.96f);
        blitSpriteScaled(fb, eyeSp_, rx, ey, scaleX * 0.96f, eyeSquashY * 0.96f);

        // Cute curved eyelashes on upper-outer corners (just like the reference image!)
        if (blinkAmount < 0.4f) {
            drawRoundedCapsule(fb, lx - 20 * scaleX, ey - 14 * scaleY, lx - 28 * scaleX, ey - 22 * scaleY, 2.3f * scaleX, lashCol, 245);
            drawRoundedCapsule(fb, lx - 14 * scaleX, ey - 19 * scaleY, lx - 19 * scaleX, ey - 28 * scaleY, 2.1f * scaleX, lashCol, 245);
            drawRoundedCapsule(fb, rx + 20 * scaleX, ey - 14 * scaleY, rx + 28 * scaleX, ey - 22 * scaleY, 2.3f * scaleX, lashCol, 245);
            drawRoundedCapsule(fb, rx + 14 * scaleX, ey - 19 * scaleY, rx + 19 * scaleX, ey - 28 * scaleY, 2.1f * scaleX, lashCol, 245);
        }

        if (blinkAmount < 0.55f) {
            float pxOff = lookX * 5.0f * scaleX;
            float pyOff = lookY * 4.0f * scaleY;

            if (expr == CharmExpression::HEART_EYES) {
                // Dark glossy iris backing + pulsing 3D coral-red hearts!
                drawFilledCircleAA(fb, lx + pxOff, ey + pyOff, 14.5f * scaleX, pupilCol, 245);
                drawFilledCircleAA(fb, rx + pxOff, ey + pyOff, 14.5f * scaleX, pupilCol, 245);
                float pulse = 1.0f + 0.06f * sinf(animTimeSec * 5.2f);
                blitSpriteScaled(fb, heartSp_, lx + pxOff, ey + pyOff + 3 * scaleY, scaleX * 0.72f * pulse, eyeSquashY * 0.72f * pulse);
                blitSpriteScaled(fb, heartSp_, rx + pxOff, ey + pyOff + 3 * scaleY, scaleX * 0.72f * pulse, eyeSquashY * 0.72f * pulse);
            } else if (expr == CharmExpression::LUCKY_STAR) {
                drawFilledCircleAA(fb, lx + pxOff, ey + pyOff, 15.0f * scaleX, pupilCol, 245);
                drawFilledCircleAA(fb, rx + pxOff, ey + pyOff, 15.0f * scaleX, pupilCol, 245);
                float pulse = 1.0f + 0.08f * sinf(animTimeSec * 7.0f);
                blitSpriteScaled(fb, starSp_, lx + pxOff, ey + pyOff, scaleX * 0.74f * pulse, eyeSquashY * 0.74f * pulse);
                blitSpriteScaled(fb, starSp_, rx + pxOff, ey + pyOff, scaleX * 0.74f * pulse, eyeSquashY * 0.74f * pulse);
            } else {
                // STARTLED: big expressive glossy pupils with bright white catchlights
                drawFilledCircleAA(fb, lx + pxOff, ey + pyOff, 12.0f * scaleX, pupilCol, 255);
                drawFilledCircleAA(fb, rx + pxOff, ey + pyOff, 12.0f * scaleX, pupilCol, 255);
                drawFilledCircleAA(fb, lx + pxOff - 4 * scaleX, ey + pyOff - 4 * scaleY, 4.0f * scaleX, rgb565(255, 255, 255), 250);
                drawFilledCircleAA(fb, rx + pxOff - 4 * scaleX, ey + pyOff - 4 * scaleY, 4.0f * scaleX, rgb565(255, 255, 255), 250);
            }
        }
    }

    // 3. Mouth by expression
    float mx = cx + lookX * 4.5f * scaleX;
    float my = cy + 32.0f * scaleY + lookY * 3.0f * scaleY;

    if (expr == CharmExpression::HEART_EYES || expr == CharmExpression::LUCKY_STAR) {
        // Wide joyful 3D open mouth with glossy pink tongue (matches reference!)
        float mw = 28.0f * scaleX;
        float mh = 22.0f * scaleY;
        int x0 = max(0, (int)(mx - mw - 2));
        int x1 = min(LCD_WIDTH - 1, (int)(mx + mw + 2));
        int y0 = max(0, (int)(my - 6 * scaleY));
        int y1 = min(LCD_HEIGHT - 1, (int)(my + mh + 2));

        for (int y = y0; y <= y1; ++y) {
            float dy = (y - my) / mh;
            uint16_t* row = fb + y * LCD_WIDTH;
            for (int x = x0; x <= x1; ++x) {
                float dx = (x - mx) / mw;
                // Flat-ish slightly curved top lip, rounded bottom U-shape
                float topEdge = -0.18f + 0.08f * dx * dx;
                float botDist = dx * dx + (dy - 0.05f) * (dy - 0.05f);
                if (dy >= topEdge && botDist <= 1.0f) {
                    // Inner mouth shading
                    uint16_t c = mouthDark;
                    // Glossy 3D pink tongue oval at bottom of mouth
                    float tx = dx / 0.62f;
                    float ty = (dy - 0.68f) / 0.44f;
                    float td = tx * tx + ty * ty;
                    if (td < 1.0f) {
                        c = (ty < -0.15f && fabsf(tx) < 0.6f) ? tongueHi : tongueCol;
                    }
                    row[x] = blend565(row[x], c, 248);
                }
            }
        }
    } else if (expr == CharmExpression::STARTLED) {
        // Cute surprised "O" mouth
        drawFilledCircleAA(fb, mx, my + 4 * scaleY, 12.5f * scaleX, mouthDark, 245);
        drawFilledCircleAA(fb, mx, my + 9 * scaleY, 6.5f * scaleX, tongueCol, 220);
    } else if (expr == CharmExpression::GIGGLE) {
        // Cute giggling cat/smile curve
        drawThickArc(fb, mx, my - 2 * scaleY, 18 * scaleX, 13 * scaleY, 20, 160, 5.5f * scaleX, mouthDark, 250);
    } else {
        // Sleepy tiny peaceful "o"
        drawFilledCircleAA(fb, mx, my + 4 * scaleY, 6.0f * scaleX, mouthDark, 210);
    }
}

// =============================================================================
// Clean Modern Geometric Clock Digits & Compact 5x7 Font
// =============================================================================

void Renderer3D::drawModernDigit(uint16_t* fb, int x, int y, int digit, int w, int h, int thick, uint16_t color) {
    // 7-segment bitmask: bit0=top, 1=topR, 2=botR, 3=bot, 4=botL, 5=topL, 6=mid
    static const uint8_t SEG[10] = {
        0b0111111, // 0
        0b0000110, // 1
        0b1011011, // 2
        0b1001111, // 3
        0b1100110, // 4
        0b1101101, // 5
        0b1111101, // 6
        0b0000111, // 7
        0b1111111, // 8
        0b1101111  // 9
    };
    if (digit < 0 || digit > 9) return;
    uint8_t m = SEG[digit];
    float r = thick * 0.5f;
    float pad = r + 1.5f;
    float xL = x + pad;
    float xR = x + w - pad;
    float yT = y + pad;
    float yM = y + h * 0.5f;
    float yB = y + h - pad;

    if (m & (1 << 0)) drawRoundedCapsule(fb, xL + r * 0.6f, yT, xR - r * 0.6f, yT, r, color, 255);
    if (m & (1 << 3)) drawRoundedCapsule(fb, xL + r * 0.6f, yB, xR - r * 0.6f, yB, r, color, 255);
    if (m & (1 << 6)) drawRoundedCapsule(fb, xL + r * 0.6f, yM, xR - r * 0.6f, yM, r, color, 255);
    if (m & (1 << 5)) drawRoundedCapsule(fb, xL, yT + r * 0.6f, xL, yM - r * 0.6f, r, color, 255);
    if (m & (1 << 1)) drawRoundedCapsule(fb, xR, yT + r * 0.6f, xR, yM - r * 0.6f, r, color, 255);
    if (m & (1 << 4)) drawRoundedCapsule(fb, xL, yM + r * 0.6f, xL, yB - r * 0.6f, r, color, 255);
    if (m & (1 << 2)) drawRoundedCapsule(fb, xR, yM + r * 0.6f, xR, yB - r * 0.6f, r, color, 255);
}

void Renderer3D::drawClockDigits(uint16_t* fb, int cx, int cy, uint8_t hour, uint8_t minute,
                                 bool colonOn, int scale, uint16_t color) {
    int dw = 22 * scale;
    int dh = 38 * scale;
    int thick = 4 * scale + 1;
    int gap = 7 * scale;
    int colonW = 12 * scale;
    int totalW = dw * 4 + gap * 3 + colonW;
    int x = cx - totalW / 2;
    int y = cy - dh / 2;

    drawModernDigit(fb, x, y, hour / 10, dw, dh, thick, color);
    x += dw + gap;
    drawModernDigit(fb, x, y, hour % 10, dw, dh, thick, color);
    x += dw + gap / 2;

    uint8_t ca = colonOn ? 250 : 70;
    drawFilledCircleAA(fb, x + colonW * 0.5f, cy - dh * 0.2f, thick * 0.52f, color, ca);
    drawFilledCircleAA(fb, x + colonW * 0.5f, cy + dh * 0.2f, thick * 0.52f, color, ca);
    x += colonW + gap / 2;

    drawModernDigit(fb, x, y, minute / 10, dw, dh, thick, color);
    x += dw + gap;
    drawModernDigit(fb, x, y, minute % 10, dw, dh, thick, color);
}

// Compact uppercase + digits + punctuation 5x7 font
static void getGlyph5x7(char c, uint8_t out[5]) {
    if (c >= 'a' && c <= 'z') c -= 32;
    static const uint8_t ZERO[5]  = {0x3E,0x51,0x49,0x45,0x3E};
    static const uint8_t ONE[5]   = {0x00,0x42,0x7F,0x40,0x00};
    static const uint8_t TWO[5]   = {0x42,0x61,0x51,0x49,0x46};
    static const uint8_t THREE[5] = {0x21,0x41,0x45,0x4B,0x31};
    static const uint8_t FOUR[5]  = {0x18,0x14,0x12,0x7F,0x10};
    static const uint8_t FIVE[5]  = {0x27,0x45,0x45,0x45,0x39};
    static const uint8_t SIX[5]   = {0x3C,0x4A,0x49,0x49,0x30};
    static const uint8_t SEVEN[5] = {0x01,0x71,0x09,0x05,0x03};
    static const uint8_t EIGHT[5] = {0x36,0x49,0x49,0x49,0x36};
    static const uint8_t NINE[5]  = {0x06,0x49,0x49,0x29,0x1E};
    static const uint8_t ALPHA[26][5] = {
        {0x7E,0x11,0x11,0x11,0x7E}, // A
        {0x7F,0x49,0x49,0x49,0x36}, // B
        {0x3E,0x41,0x41,0x41,0x22}, // C
        {0x7F,0x41,0x41,0x22,0x1C}, // D
        {0x7F,0x49,0x49,0x49,0x41}, // E
        {0x7F,0x09,0x09,0x09,0x01}, // F
        {0x3E,0x41,0x49,0x49,0x7A}, // G
        {0x7F,0x08,0x08,0x08,0x7F}, // H
        {0x00,0x41,0x7F,0x41,0x00}, // I
        {0x20,0x40,0x41,0x3F,0x01}, // J
        {0x7F,0x08,0x14,0x22,0x41}, // K
        {0x7F,0x40,0x40,0x40,0x40}, // L
        {0x7F,0x02,0x0C,0x02,0x7F}, // M
        {0x7F,0x04,0x08,0x10,0x7F}, // N
        {0x3E,0x41,0x41,0x41,0x3E}, // O
        {0x7F,0x09,0x09,0x09,0x06}, // P
        {0x3E,0x41,0x51,0x21,0x5E}, // Q
        {0x7F,0x09,0x19,0x29,0x46}, // R
        {0x46,0x49,0x49,0x49,0x31}, // S
        {0x01,0x01,0x7F,0x01,0x01}, // T
        {0x3F,0x40,0x40,0x40,0x3F}, // U
        {0x1F,0x20,0x40,0x20,0x1F}, // V
        {0x3F,0x40,0x38,0x40,0x3F}, // W
        {0x63,0x14,0x08,0x14,0x63}, // X
        {0x07,0x08,0x70,0x08,0x07}, // Y
        {0x61,0x51,0x49,0x45,0x43}  // Z
    };
    const uint8_t* src = nullptr;
    static const uint8_t COLON[5]  = {0x00,0x36,0x36,0x00,0x00};
    static const uint8_t PCT[5]    = {0x23,0x13,0x08,0x64,0x62};
    static const uint8_t AMP[5]    = {0x36,0x49,0x55,0x22,0x50};
    static const uint8_t DASH[5]   = {0x08,0x08,0x08,0x08,0x08};
    static const uint8_t DOT[5]    = {0x00,0x60,0x60,0x00,0x00};
    static const uint8_t BANG[5]   = {0x00,0x00,0x5F,0x00,0x00};
    static const uint8_t STAR[5]   = {0x14,0x08,0x3E,0x08,0x14};
    static const uint8_t BLANK[5]  = {0,0,0,0,0};

    if (c >= '0' && c <= '9') {
        const uint8_t* d[] = {ZERO,ONE,TWO,THREE,FOUR,FIVE,SIX,SEVEN,EIGHT,NINE};
        src = d[c - '0'];
    } else if (c >= 'A' && c <= 'Z') {
        src = ALPHA[c - 'A'];
    } else if (c == ':') src = COLON;
    else if (c == '%') src = PCT;
    else if (c == '&') src = AMP;
    else if (c == '-') src = DASH;
    else if (c == '.') src = DOT;
    else if (c == '!') src = BANG;
    else if (c == '*') src = STAR;
    else src = BLANK;

    memcpy(out, src, 5);
}

void Renderer3D::drawText(uint16_t* fb, int x, int y, const char* text, uint16_t color, int scale, uint8_t alpha) {
    int cx = x;
    while (*text) {
        uint8_t g[5];
        getGlyph5x7(*text++, g);
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = g[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    int px0 = cx + col * scale;
                    int py0 = y + row * scale;
                    for (int dy = 0; dy < scale; ++dy) {
                        int py = py0 + dy;
                        if (py < 0 || py >= LCD_HEIGHT) continue;
                        uint16_t* dst = fb + py * LCD_WIDTH;
                        for (int dx = 0; dx < scale; ++dx) {
                            int px = px0 + dx;
                            if (px >= 0 && px < LCD_WIDTH) {
                                dst[px] = blend565(dst[px], color, alpha);
                            }
                        }
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

void Renderer3D::drawTextCentered(uint16_t* fb, int cx, int y, const char* text, uint16_t color, int scale, uint8_t alpha) {
    int len = strlen(text);
    int w = len * 6 * scale - scale;
    drawText(fb, cx - w / 2, y, text, color, scale, alpha);
}

void Renderer3D::drawBatteryIcon(uint16_t* fb, int x, int y, int percent, bool charging) {
    uint16_t col = charging ? rgb565(120, 255, 160) :
                   (percent < 20 ? rgb565(255, 90, 90) : rgb565(220, 235, 255));
    // Outer body (22x11)
    for (int px = x; px < x + 22; ++px) {
        fb[y * LCD_WIDTH + px] = blend565(fb[y * LCD_WIDTH + px], col, 190);
        fb[(y + 10) * LCD_WIDTH + px] = blend565(fb[(y + 10) * LCD_WIDTH + px], col, 190);
    }
    for (int py = y; py <= y + 10; ++py) {
        fb[py * LCD_WIDTH + x] = blend565(fb[py * LCD_WIDTH + x], col, 190);
        fb[py * LCD_WIDTH + x + 21] = blend565(fb[py * LCD_WIDTH + x + 21], col, 190);
    }
    // Cap
    for (int py = y + 3; py <= y + 7; ++py) {
        fb[py * LCD_WIDTH + x + 22] = col;
        fb[py * LCD_WIDTH + x + 23] = col;
    }
    // Fill bar
    int fillW = (18 * constrain(percent, 0, 100)) / 100;
    for (int py = y + 2; py <= y + 8; ++py) {
        for (int px = x + 2; px < x + 2 + fillW; ++px) {
            fb[py * LCD_WIDTH + px] = col;
        }
    }
}

void Renderer3D::drawPageDots(uint16_t* fb, int cx, int y, int current, int total) {
    int spacing = 16;
    int startX = cx - ((total - 1) * spacing) / 2;
    for (int i = 0; i < total; ++i) {
        bool active = (i == current);
        drawFilledCircleAA(fb, (float)(startX + i * spacing), (float)y,
                           active ? 4.2f : 2.8f,
                           active ? rgb565(255, 224, 120) : rgb565(180, 190, 210),
                           active ? 245 : 95);
    }
}
