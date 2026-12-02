#pragma once
#include <Arduino.h>
#include "board_hw.h"
#include "renderer3d.h"

enum class AppMode : uint8_t {
    CHARM_PLAY = 0,
    GLASS_CLOCK = 1,
    FORTUNE_CARD = 2,
    MODE_COUNT = 3
};

class CharmApp {
public:
    void begin(Renderer3D* renderer);
    void update(float dt, const TouchState& touch, const ImuState& imu,
                const RtcTime& rtc, const BatteryState& bat, bool bootBtn);
    void render(uint16_t* fb, const RtcTime& rtc, const BatteryState& bat);

    uint8_t desiredBrightness() const { return targetBrightness_; }

private:
    void initSparkles();
    void spawnBurst(float x, float y, int count, uint16_t primaryCol);
    void triggerFortune();
    void updatePhysics(float dt, const TouchState& touch, const ImuState& imu);
    void updateSparkles(float dt, const ImuState& imu);

    Renderer3D* gfx_ = nullptr;
    AppMode mode_ = AppMode::CHARM_PLAY;

    // 3D Charm position, velocity, spring squash/stretch
    float charmX_ = LCD_WIDTH * 0.5f;
    float charmY_ = LCD_HEIGHT * 0.54f;
    float charmVx_ = 0.0f;
    float charmVy_ = 0.0f;
    float scaleX_ = 1.0f;
    float scaleY_ = 1.0f;
    float lookX_ = 0.0f;
    float lookY_ = 0.0f;

    // Expression & interaction timers
    CharmExpression expr_ = CharmExpression::HEART_EYES;
    float animTime_ = 0.0f;
    float dodgeTimer_ = 0.0f;
    float giggleTimer_ = 0.0f;
    float starComboTimer_ = 0.0f;
    float blinkTimer_ = 2.8f;
    float blinkAmt_ = 0.0f;
    float idleTimer_ = 0.0f;
    int dodgeCombo_ = 0;
    float comboResetTimer_ = 0.0f;
    uint8_t targetBrightness_ = 230;

    // Fortune state
    int fortuneIdx_ = 0;
    float fortuneReveal_ = 1.0f;

    // Sparkles pool (ambient + bursts)
    static constexpr int MAX_SPARKLES = 48;
    Sparkle sparkles_[MAX_SPARKLES];
};
