#include "charm_app.h"
#include <math.h>
#include <stdio.h>

struct FortuneEntry {
    const char* title;
    const char* subtitle;
    uint16_t auraColor;
    CharmExpression expr;
};

static const FortuneEntry FORTUNES[] = {
    {"GREAT BLESSING", "MAGIC FINDS YOU",  Renderer3D::rgb565(255, 195, 55),  CharmExpression::LUCKY_STAR},
    {"LOVE & JOY",     "HEARTS ALIGN",     Renderer3D::rgb565(255, 85, 125),  CharmExpression::HEART_EYES},
    {"LUCKY STAR",     "WISH GRANTED",     Renderer3D::rgb565(95, 205, 255),  CharmExpression::LUCKY_STAR},
    {"GOLDEN FLOW",    "ABUNDANCE AHEAD",  Renderer3D::rgb565(255, 165, 45),  CharmExpression::GIGGLE},
    {"SERENDIPITY",    "SWEET SURPRISE",   Renderer3D::rgb565(205, 115, 255), CharmExpression::HEART_EYES},
    {"BRIGHT PATH",    "SMOOTH SAILING",   Renderer3D::rgb565(90, 240, 185),  CharmExpression::GIGGLE},
    {"PURE SPARKLE",   "SHINE TODAY!",     Renderer3D::rgb565(255, 220, 95),  CharmExpression::LUCKY_STAR}
};
static constexpr int NUM_FORTUNES = sizeof(FORTUNES) / sizeof(FORTUNES[0]);

static inline float randf(float lo, float hi) {
    return lo + ((float)random(0, 10000) / 10000.0f) * (hi - lo);
}

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

void CharmApp::begin(Renderer3D* renderer) {
    gfx_ = renderer;
    randomSeed(esp_random());
    initSparkles();
}

void CharmApp::initSparkles() {
    static const uint16_t PALETTE[4] = {
        Renderer3D::rgb565(255, 232, 130), // Warm gold
        Renderer3D::rgb565(255, 165, 210), // Pastel rose
        Renderer3D::rgb565(155, 230, 255), // Glass cyan
        Renderer3D::rgb565(255, 255, 255)  // Pure star white
    };
    for (int i = 0; i < MAX_SPARKLES; ++i) {
        bool ambient = (i < 18);
        sparkles_[i].burst = !ambient;
        sparkles_[i].x = randf(28, LCD_WIDTH - 28);
        sparkles_[i].y = randf(36, LCD_HEIGHT - 36);
        sparkles_[i].vx = randf(-8.0f, 8.0f);
        sparkles_[i].vy = randf(-16.0f, -5.0f);
        sparkles_[i].size = randf(0.45f, 1.15f);
        sparkles_[i].phase = randf(0.0f, 6.283f);
        sparkles_[i].color = PALETTE[i % 4];
        sparkles_[i].maxLife = ambient ? 1.0f : 0.0f;
        sparkles_[i].life = ambient ? 1.0f : 0.0f;
    }
}

void CharmApp::spawnBurst(float x, float y, int count, uint16_t primaryCol) {
    int spawned = 0;
    for (int i = 18; i < MAX_SPARKLES && spawned < count; ++i) {
        if (sparkles_[i].life <= 0.01f) {
            float ang = randf(0.0f, 6.28318f);
            float spd = randf(75.0f, 240.0f);
            sparkles_[i].burst = true;
            sparkles_[i].x = x + randf(-12.0f, 12.0f);
            sparkles_[i].y = y + randf(-12.0f, 12.0f);
            sparkles_[i].vx = cosf(ang) * spd;
            sparkles_[i].vy = sinf(ang) * spd;
            sparkles_[i].size = randf(0.55f, 1.25f);
            sparkles_[i].phase = randf(0.0f, 6.283f);
            sparkles_[i].maxLife = randf(0.42f, 0.85f);
            sparkles_[i].life = sparkles_[i].maxLife;
            sparkles_[i].color = (spawned % 3 == 0) ? Renderer3D::rgb565(255, 255, 255) : primaryCol;
            spawned++;
        }
    }
}

void CharmApp::triggerFortune() {
    mode_ = AppMode::FORTUNE_CARD;
    fortuneIdx_ = (fortuneIdx_ + 1 + (esp_random() % (NUM_FORTUNES - 1))) % NUM_FORTUNES;
    fortuneReveal_ = 0.0f;
    idleTimer_ = 0.0f;
    charmX_ = LCD_WIDTH * 0.5f;
    charmY_ = 165.0f;
    charmVx_ = 0.0f;
    charmVy_ = -120.0f;
    spawnBurst(charmX_, charmY_, 22, FORTUNES[fortuneIdx_].auraColor);
}

void CharmApp::update(float dt, const TouchState& touch, const ImuState& imu,
                      const RtcTime& rtc, const BatteryState& bat, bool bootBtn) {
    (void)rtc;
    (void)bat;
    animTime_ += dt;

    // Wake / activity tracking for AMOLED battery friendliness
    if (touch.touching || touch.justPressed || imu.shakeDetected || bootBtn) {
        idleTimer_ = 0.0f;
        targetBrightness_ = 232;
    } else {
        idleTimer_ += dt;
        if (idleTimer_ > 30.0f) {
            targetBrightness_ = 70; // Cozy dim mode
        } else {
            targetBrightness_ = 232;
        }
    }

    // Mode switching via horizontal swipe or BOOT button
    if (touch.swipeDir != 0) {
        int m = ((int)mode_ + (touch.swipeDir < 0 ? 1 : -1) + (int)AppMode::MODE_COUNT) % (int)AppMode::MODE_COUNT;
        mode_ = (AppMode)m;
        spawnBurst(LCD_WIDTH * 0.5f, LCD_HEIGHT * 0.5f, 10, Renderer3D::rgb565(255, 225, 110));
    } else if (bootBtn) {
        int m = ((int)mode_ + 1) % (int)AppMode::MODE_COUNT;
        mode_ = (AppMode)m;
        spawnBurst(LCD_WIDTH * 0.5f, LCD_HEIGHT * 0.5f, 10, Renderer3D::rgb565(160, 225, 255));
    }

    // Shake anywhere draws a fresh lucky fortune!
    if (imu.shakeDetected) {
        triggerFortune();
    }

    // Tap in Fortune mode draws another fortune
    if (mode_ == AppMode::FORTUNE_CARD && touch.justPressed && touch.y > 250) {
        triggerFortune();
    }

    if (fortuneReveal_ < 1.0f) {
        fortuneReveal_ = clampf(fortuneReveal_ + dt * 2.8f, 0.0f, 1.0f);
    }

    updatePhysics(dt, touch, imu);
    updateSparkles(dt, imu);
}

void CharmApp::updatePhysics(float dt, const TouchState& touch, const ImuState& imu) {
    // Anchor home position based on active mode
    float homeX = LCD_WIDTH * 0.5f;
    float homeY = (mode_ == AppMode::CHARM_PLAY) ? 245.0f :
                  (mode_ == AppMode::GLASS_CLOCK) ? 318.0f : 165.0f;

    float minX = 86.0f, maxX = LCD_WIDTH - 86.0f;
    float minY = (mode_ == AppMode::CHARM_PLAY) ? 148.0f :
                 (mode_ == AppMode::GLASS_CLOCK) ? 268.0f : 112.0f;
    float maxY = (mode_ == AppMode::FORTUNE_CARD) ? 210.0f : (LCD_HEIGHT - 90.0f);

    // Subtle floating idle bob + IMU tilt parallax
    float bobX = sinf(animTime_ * 1.45f) * 8.0f + imu.tiltX * 26.0f;
    float bobY = cosf(animTime_ * 2.1f)  * 9.0f + imu.tiltY * 22.0f;

    // Gentle spring pull back toward home (weak enough that it stays playful!)
    float springK = (dodgeTimer_ > 0.0f) ? 2.2f : 5.5f;
    charmVx_ += ((homeX + bobX) - charmX_) * springK * dt;
    charmVy_ += ((homeY + bobY) - charmY_) * springK * dt;

    // -------------------------------------------------------------------------
    // SIGNATURE TOUCH-ESCAPE PHYSICS!
    // When your finger approaches or taps the charm, it squishes & darts away!
    // -------------------------------------------------------------------------
    float escapeRadius = (mode_ == AppMode::GLASS_CLOCK) ? 110.0f : 138.0f;
    if (touch.touching) {
        float dx = charmX_ - touch.x;
        float dy = charmY_ - touch.y;
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist < escapeRadius) {
            float nx, ny;
            if (dist < 18.0f) {
                // Directly tapped! Pick a lively escape angle toward open screen space
                float toCenterX = homeX - charmX_;
                float toCenterY = homeY - charmY_;
                float ang = atan2f(toCenterY, toCenterX) + randf(-1.2f, 1.2f);
                nx = cosf(ang);
                ny = sinf(ang);
            } else {
                nx = dx / dist;
                ny = dy / dist;
                // Add slight tangential swerve so it dodges smoothly around corners
                float swerve = (charmX_ < LCD_WIDTH * 0.5f) ? 0.32f : -0.32f;
                float tx = -ny * swerve;
                float ty =  nx * swerve;
                nx += tx; ny += ty;
                float nl = sqrtf(nx * nx + ny * ny);
                nx /= nl; ny /= nl;
            }

            float proximity = 1.0f - (dist / escapeRadius);
            float impulse = (touch.justPressed ? 780.0f : 520.0f) * (0.45f + proximity * 0.95f);
            charmVx_ += nx * impulse * (touch.justPressed ? 1.0f : dt * 9.5f);
            charmVy_ += ny * impulse * (touch.justPressed ? 1.0f : dt * 9.5f);

            // Trigger startled dodge reaction + sparkle burst!
            if (dodgeTimer_ <= 0.12f || touch.justPressed) {
                dodgeCombo_++;
                comboResetTimer_ = 3.2f;
                spawnBurst(charmX_, charmY_, touch.justPressed ? 14 : 6,
                           Renderer3D::rgb565(255, 225, 110));
                if (dodgeCombo_ >= 5) {
                    starComboTimer_ = 2.4f;
                    dodgeCombo_ = 0;
                    spawnBurst(charmX_, charmY_, 22, Renderer3D::rgb565(255, 145, 210));
                }
            }
            dodgeTimer_ = 0.55f;
            giggleTimer_ = 0.0f;
        }
    }

    // Velocity damping (smooth buttery glide)
    float damp = expf(-4.2f * dt);
    charmVx_ *= damp;
    charmVy_ *= damp;

    // Clamp max velocity
    float speed = sqrtf(charmVx_ * charmVx_ + charmVy_ * charmVy_);
    if (speed > 860.0f) {
        charmVx_ = (charmVx_ / speed) * 860.0f;
        charmVy_ = (charmVy_ / speed) * 860.0f;
        speed = 860.0f;
    }

    charmX_ += charmVx_ * dt;
    charmY_ += charmVy_ * dt;

    // Elastic bounce off safe bounds (respecting 55px rounded AMOLED glass corners)
    if (charmX_ < minX) { charmX_ = minX; charmVx_ = fabsf(charmVx_) * 0.72f; }
    if (charmX_ > maxX) { charmX_ = maxX; charmVx_ = -fabsf(charmVx_) * 0.72f; }
    if (charmY_ < minY) { charmY_ = minY; charmVy_ = fabsf(charmVy_) * 0.72f; }
    if (charmY_ > maxY) { charmY_ = maxY; charmVy_ = -fabsf(charmVy_) * 0.72f; }

    // Pixar-style squash & stretch from velocity + gentle breathing
    float baseScale = (mode_ == AppMode::GLASS_CLOCK) ? 0.72f :
                      (mode_ == AppMode::FORTUNE_CARD) ? 0.84f : 1.0f;
    float breathe = 1.0f + 0.024f * sinf(animTime_ * 3.1f);
    float stretch = clampf(speed / 2400.0f, 0.0f, 0.16f);
    float targetSX = baseScale * (breathe + (fabsf(charmVx_) > fabsf(charmVy_) ? stretch : -stretch * 0.65f));
    float targetSY = baseScale * ((2.0f - breathe) + (fabsf(charmVy_) >= fabsf(charmVx_) ? stretch : -stretch * 0.65f));
    scaleX_ += (targetSX - scaleX_) * clampf(dt * 18.0f, 0.0f, 1.0f);
    scaleY_ += (targetSY - scaleY_) * clampf(dt * 18.0f, 0.0f, 1.0f);

    // Eye tracking: look at finger when touched, otherwise follow IMU tilt & motion
    float targetLX = imu.tiltX * 0.85f + clampf(charmVx_ / 500.0f, -0.5f, 0.5f);
    float targetLY = imu.tiltY * 0.85f + clampf(charmVy_ / 500.0f, -0.5f, 0.5f);
    if (touch.touching) {
        targetLX = clampf((touch.x - charmX_) / 110.0f, -1.0f, 1.0f);
        targetLY = clampf((touch.y - charmY_) / 110.0f, -1.0f, 1.0f);
    }
    lookX_ += (targetLX - lookX_) * clampf(dt * 12.0f, 0.0f, 1.0f);
    lookY_ += (targetLY - lookY_) * clampf(dt * 12.0f, 0.0f, 1.0f);

    // Expression state machine
    if (dodgeTimer_ > 0.0f) {
        dodgeTimer_ -= dt;
        if (dodgeTimer_ <= 0.0f) {
            giggleTimer_ = 0.95f; // Cheeky giggle after escaping!
        }
    }
    if (giggleTimer_ > 0.0f) giggleTimer_ -= dt;
    if (starComboTimer_ > 0.0f) starComboTimer_ -= dt;
    if (comboResetTimer_ > 0.0f) {
        comboResetTimer_ -= dt;
        if (comboResetTimer_ <= 0.0f) dodgeCombo_ = 0;
    }

    if (mode_ == AppMode::FORTUNE_CARD) {
        expr_ = FORTUNES[fortuneIdx_].expr;
    } else if (starComboTimer_ > 0.0f) {
        expr_ = CharmExpression::LUCKY_STAR;
    } else if (dodgeTimer_ > 0.0f) {
        expr_ = CharmExpression::STARTLED;
    } else if (giggleTimer_ > 0.0f) {
        expr_ = CharmExpression::GIGGLE;
    } else if (idleTimer_ > 22.0f) {
        expr_ = CharmExpression::SLEEPY;
    } else {
        expr_ = CharmExpression::HEART_EYES;
    }

    // Natural blinking every 3-5 seconds
    blinkTimer_ -= dt;
    if (blinkTimer_ <= 0.0f) {
        blinkAmt_ = sinf((-blinkTimer_ / 0.16f) * 3.14159f);
        if (blinkTimer_ <= -0.16f) {
            blinkAmt_ = 0.0f;
            blinkTimer_ = randf(2.6f, 5.2f);
        }
    } else {
        blinkAmt_ = 0.0f;
    }
}

void CharmApp::updateSparkles(float dt, const ImuState& imu) {
    for (int i = 0; i < MAX_SPARKLES; ++i) {
        Sparkle& s = sparkles_[i];
        if (!s.burst) {
            // Gentle floating ambient sparkles with subtle IMU parallax
            s.x += (s.vx - imu.tiltX * 16.0f) * dt;
            s.y += (s.vy - imu.tiltY * 12.0f) * dt;
            if (s.y < 16) s.y = LCD_HEIGHT - 16;
            if (s.y > LCD_HEIGHT - 16) s.y = 16;
            if (s.x < 16) s.x = LCD_WIDTH - 16;
            if (s.x > LCD_WIDTH - 16) s.x = 16;
        } else if (s.life > 0.0f) {
            s.life -= dt;
            s.x += s.vx * dt;
            s.y += s.vy * dt;
            s.vx *= expf(-2.6f * dt);
            s.vy *= expf(-2.6f * dt);
        }
    }
}

void CharmApp::render(uint16_t* fb, const RtcTime& rtc, const BatteryState& bat) {
    if (!gfx_) return;

    // 1. Pure black AMOLED canvas (infinite contrast + ultra-low power)
    gfx_->clear(fb);

    // 2. Ambient radial glow behind the 3D charm
    uint16_t auraCol = (mode_ == AppMode::FORTUNE_CARD) ? FORTUNES[fortuneIdx_].auraColor :
                       (expr_ == CharmExpression::LUCKY_STAR) ? Renderer3D::rgb565(255, 120, 215) :
                       (expr_ == CharmExpression::STARTLED) ? Renderer3D::rgb565(90, 200, 255) :
                       Renderer3D::rgb565(255, 165, 55);
    uint8_t auraPulse = (uint8_t)(128 + 28 * sinf(animTime_ * 2.4f));
    gfx_->drawAura(fb, (int)charmX_, (int)charmY_, auraCol, auraPulse);

    // 3. Background ambient sparkles
    for (int i = 0; i < 18; ++i) {
        const Sparkle& s = sparkles_[i];
        float tw = 0.5f + 0.5f * sinf(animTime_ * 3.6f + s.phase);
        uint8_t a = (uint8_t)(55 + tw * 175);
        gfx_->drawSparkle(fb, s.x, s.y, s.size * (0.7f + tw * 0.45f), s.color, a);
    }

    // 4. Mode-specific glassmorphic UI
    bool colonOn = ((rtc.second % 2) == 0);
    const uint16_t glassTint = Renderer3D::rgb565(75, 95, 135);
    const uint16_t white = Renderer3D::rgb565(255, 255, 255);
    const uint16_t softGold = Renderer3D::rgb565(255, 224, 130);

    if (mode_ == AppMode::CHARM_PLAY) {
        // Sleek floating glassmorphic clock & battery pill at top (inside 55px corner safe area)
        gfx_->drawGlassCard(fb, 68, 22, 232, 54, 24, glassTint, 64, 130);
        char timeBuf[8];
        snprintf(timeBuf, sizeof(timeBuf), "%02u%c%02u", rtc.hour, colonOn ? ':' : ' ', rtc.minute);
        gfx_->drawText(fb, 94, 38, timeBuf, white, 3, 250);
        gfx_->drawBatteryIcon(fb, 258, 43, bat.percent, bat.charging);

        // 3D glossy escaping lucky charm!
        gfx_->drawCharm3D(fb, charmX_, charmY_, scaleX_, scaleY_, lookX_, lookY_, expr_, animTime_, blinkAmt_);

        // Subtle glassmorphic hint pill when combo triggers
        if (starComboTimer_ > 0.0f) {
            gfx_->drawGlassCard(fb, 94, 368, 180, 36, 18, Renderer3D::rgb565(180, 95, 160), 85, 145);
            gfx_->drawTextCentered(fb, LCD_WIDTH / 2, 379, "* LUCKY CHARM *", softGold, 2, 255);
        }
    } else if (mode_ == AppMode::GLASS_CLOCK) {
        // Large frosted glassmorphic clock card
        gfx_->drawGlassCard(fb, 28, 42, 312, 166, 30, glassTint, 72, 145);
        gfx_->drawClockDigits(fb, LCD_WIDTH / 2, 112, rtc.hour, rtc.minute, colonOn, 2, white);

        char subBuf[24];
        static const char* DAYS[7] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
        static const char* MONS[12] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        snprintf(subBuf, sizeof(subBuf), "%s %s %02u  %d%%",
                 DAYS[rtc.weekday % 7], MONS[(rtc.month - 1) % 12], rtc.day, bat.percent);
        gfx_->drawTextCentered(fb, LCD_WIDTH / 2, 174, subBuf, softGold, 2, 220);

        // Mini peeking 3D charm below that still dodges taps!
        gfx_->drawCharm3D(fb, charmX_, charmY_, scaleX_, scaleY_, lookX_, lookY_, expr_, animTime_, blinkAmt_);
    } else {
        // FORTUNE_CARD (Omikuji) mode
        const FortuneEntry& f = FORTUNES[fortuneIdx_];
        gfx_->drawCharm3D(fb, charmX_, charmY_, scaleX_, scaleY_, lookX_, lookY_, expr_, animTime_, blinkAmt_);

        int cardY = 262 + (int)((1.0f - fortuneReveal_) * 45.0f);
        gfx_->drawGlassCard(fb, 34, cardY, 300, 126, 28, f.auraColor, 58, 155);
        gfx_->drawTextCentered(fb, LCD_WIDTH / 2, cardY + 24, f.title, softGold, 2, 255);
        gfx_->drawTextCentered(fb, LCD_WIDTH / 2, cardY + 58, f.subtitle, white, 2, 235);
        gfx_->drawTextCentered(fb, LCD_WIDTH / 2, cardY + 94, "SHAKE OR TAP AGAIN", Renderer3D::rgb565(200, 215, 235), 1, 175);
    }

    // 5. Foreground burst sparkles (always on top for extra magical pop!)
    for (int i = 18; i < MAX_SPARKLES; ++i) {
        const Sparkle& s = sparkles_[i];
        if (s.life > 0.01f) {
            float t = s.life / fmaxf(s.maxLife, 0.01f);
            uint8_t a = (uint8_t)(t * 255.0f);
            gfx_->drawSparkle(fb, s.x, s.y, s.size * (0.45f + t * 0.85f), s.color, a);
        }
    }

    // 6. Subtle page indicator dots at bottom
    gfx_->drawPageDots(fb, LCD_WIDTH / 2, LCD_HEIGHT - 24, (int)mode_, (int)AppMode::MODE_COUNT);
}
