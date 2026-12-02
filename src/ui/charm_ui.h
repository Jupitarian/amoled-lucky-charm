#pragma once
#include <lvgl.h>
#include "../hal/board_hw.h"
#include "../sys/storage.h"
#include "../assets/companions.h"
#include "particles.h"

enum class CharmScreen : uint8_t {
    COMPANION = 0,
    FORTUNE   = 1,
    STAR_JAR  = 2,
    COUNT     = 3
};

class CharmUI {
public:
    bool begin(CharmSaveData* saveData);

    // Called every frame (~60 FPS) with latest touch, clock, battery, and dim state
    void update(float dt, const TouchState& touch, const RtcTime& rtc,
                const BatteryState& bat, bool isDimmed, bool bootBtn);

    // Trigger a fresh Daily Luck Draw (from 1.5s long press OR IMU shake)
    void triggerDailyLuckDraw();

private:
    void buildBackgroundOrbs();
    void buildTopStatusPill();
    void buildScreenCompanion();
    void buildScreenFortune();
    void buildScreenStarJar();
    void buildLongPressRing();
    void buildPageDots();

    void handleGestures(float dt, const TouchState& touch);
    void switchScreen(CharmScreen target, int dir);
    void cycleCompanion();
    void triggerTapReaction(int16_t tx, int16_t ty);
    void showFloatingWord(const char* word, uint32_t colorHex);
    void refreshFortuneCard();
    void refreshStarJar();
    void refreshLuckMeter();
    void updatePageDots();

    bool isPointOnCharacter(int16_t x, int16_t y) const;

    CharmSaveData* save_ = nullptr;
    CompanionRenderer compRenderer_;
    ParticleSystem particles_;

    CharmScreen activeScreen_ = CharmScreen::COMPANION;
    CompanionMood mood_ = CompanionMood::IDLE;

    // Root & pages container (slides horizontally for smooth swipe transitions)
    lv_obj_t* root_ = nullptr;
    lv_obj_t* orbTop_ = nullptr;
    lv_obj_t* orbBot_ = nullptr;
    lv_obj_t* pagesContainer_ = nullptr;
    lv_obj_t* pageObj_[3] = {nullptr, nullptr, nullptr};
    lv_obj_t* dotObj_[3]  = {nullptr, nullptr, nullptr};

    // Top status glass pill
    lv_obj_t* lblTime_ = nullptr;
    lv_obj_t* lblCompName_ = nullptr;
    lv_obj_t* lblBat_ = nullptr;

    // Screen 1: Companion View widgets
    lv_obj_t* petImg_ = nullptr;
    lv_obj_t* lblToast_ = nullptr;
    lv_obj_t* luckBar_ = nullptr;
    lv_obj_t* lblLuckPct_ = nullptr;
    lv_obj_t* lblHint_ = nullptr;

    // Screen 2: Daily Fortune Card widgets
    lv_obj_t* lblFortScore_ = nullptr;
    lv_obj_t* lblFortHead_ = nullptr;
    lv_obj_t* lblFortMsg_ = nullptr;

    // Screen 3: Star Jar widgets
    lv_obj_t* lblStarTotal_ = nullptr;
    lv_obj_t* lblStarRank_ = nullptr;
    lv_obj_t* jarStars_[16] = {nullptr};

    // Long-press 1.5s glowing charge ring
    lv_obj_t* chargeArc_ = nullptr;

    // Timers & gesture state
    float animTime_ = 0.0f;
    float spriteAccum_ = 0.0f;
    float happyTimer_ = 0.0f;
    float pettedTimer_ = 0.0f;
    float toastTimer_ = 0.0f;
    float petAccum_ = 0.0f;
    float longPressTimer_ = 0.0f;
    bool  longPressActive_ = false;
    bool  longPressCharged_ = false;
    bool  touchStartedOnPet_ = false;
    bool  wasDragged_ = false;
    uint32_t lastBlankTapMs_ = 0;
    uint32_t lastClockUpdateMs_ = 0;
    int   tapWordIdx_ = 0;
};
