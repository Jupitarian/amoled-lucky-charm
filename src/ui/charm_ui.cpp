#include "charm_ui.h"
#include "theme.h"
#include "../assets/fortunes.h"
#include "../sys/hw_hooks.h"
#include "../hal/board_config.h"
#include <Arduino.h>
#include <math.h>
#include <stdio.h>

static void animSetX(void* var, int32_t v) { lv_obj_set_x((lv_obj_t*)var, (lv_coord_t)v); }
static void animSetY(void* var, int32_t v) { lv_obj_set_y((lv_obj_t*)var, (lv_coord_t)v); }
static void animSetOpa(void* var, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)var, (lv_opa_t)v, 0); }

bool CharmUI::begin(CharmSaveData* saveData) {
    save_ = saveData;
    if (!compRenderer_.begin()) {
        Serial.println("[UI] Companion sprite buffer allocation failed!");
        return false;
    }

    root_ = lv_scr_act();
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_style_bg_color(root_, Theme::bgBlack(), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    buildBackgroundOrbs();

    // Sliding 3-page container (width = 3 * LCD_WIDTH)
    pagesContainer_ = lv_obj_create(root_);
    lv_obj_remove_style_all(pagesContainer_);
    lv_obj_set_size(pagesContainer_, LCD_WIDTH * 3, LCD_HEIGHT);
    lv_obj_set_pos(pagesContainer_, 0, 0);
    lv_obj_clear_flag(pagesContainer_, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    buildScreenCompanion();
    buildScreenFortune();
    buildScreenStarJar();

    // Top glassmorphic status pill, particle layer, long-press ring & page dots
    buildTopStatusPill();
    particles_.begin(root_);
    buildLongPressRing();
    buildPageDots();

    // Render initial companion frame & sync saved state
    compRenderer_.renderFrame((CompanionType)save_->companionId, CompanionMood::IDLE, 0.0f);
    lv_img_set_src(petImg_, compRenderer_.imageDesc());
    refreshLuckMeter();
    refreshFortuneCard();
    refreshStarJar();
    updatePageDots();

    return true;
}

void CharmUI::buildBackgroundOrbs() {
    // Soft simulated gradient glow orbs behind frosted glass cards (no Gaussian blur!)
    orbTop_ = lv_obj_create(root_);
    lv_obj_remove_style_all(orbTop_);
    lv_obj_set_size(orbTop_, 260, 260);
    lv_obj_set_pos(orbTop_, -40, 30);
    lv_obj_set_style_radius(orbTop_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(orbTop_, lv_color_hex(0x3B1D6E), 0);
    lv_obj_set_style_bg_grad_color(orbTop_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_grad_dir(orbTop_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(orbTop_, LV_OPA_50, 0);
    lv_obj_clear_flag(orbTop_, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    orbBot_ = lv_obj_create(root_);
    lv_obj_remove_style_all(orbBot_);
    lv_obj_set_size(orbBot_, 260, 260);
    lv_obj_set_pos(orbBot_, 145, 195);
    lv_obj_set_style_radius(orbBot_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(orbBot_, lv_color_hex(0x162C5A), 0);
    lv_obj_set_style_bg_grad_color(orbBot_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_grad_dir(orbBot_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(orbBot_, LV_OPA_50, 0);
    lv_obj_clear_flag(orbBot_, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

void CharmUI::buildTopStatusPill() {
    // Centered inside 55px rounded glass corners
    lv_obj_t* pill = lv_obj_create(root_);
    lv_obj_remove_style_all(pill);
    lv_obj_set_size(pill, 246, 38);
    lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, 18);
    Theme::applyGlassCard(pill, 19, 0xDCE6FF, LV_OPA_20);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE);

    lblTime_ = lv_label_create(pill);
    lv_obj_set_style_text_font(lblTime_, Theme::fontSecondary(), 0);
    lv_obj_set_style_text_color(lblTime_, Theme::textPrimary(), 0);
    lv_label_set_text(lblTime_, "12:00");
    lv_obj_align(lblTime_, LV_ALIGN_LEFT_MID, 16, 0);

    lblCompName_ = lv_label_create(pill);
    lv_obj_set_style_text_font(lblCompName_, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(lblCompName_, Theme::accentGold(), 0);
    lv_label_set_text(lblCompName_, CompanionRenderer::name((CompanionType)save_->companionId));
    lv_obj_align(lblCompName_, LV_ALIGN_CENTER, 8, 0);

    lblBat_ = lv_label_create(pill);
    lv_obj_set_style_text_font(lblBat_, Theme::fontMicro(), 0);
    lv_obj_set_style_text_color(lblBat_, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(lblBat_, LV_OPA_80, 0);
    lv_label_set_text(lblBat_, "100%");
    lv_obj_align(lblBat_, LV_ALIGN_RIGHT_MID, -14, 0);
}

// =============================================================================
// SCREEN 1: Companion View (Glassmorphic Card + Interactive Pet + Luck Meter)
// =============================================================================
void CharmUI::buildScreenCompanion() {
    lv_obj_t* page = lv_obj_create(pagesContainer_);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_pos(page, 0, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    pageObj_[0] = page;

    // Main frosted glassmorphic sanctuary card
    lv_obj_t* card = lv_obj_create(page);
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, 316, 330);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 12);
    Theme::applyGlassCard(card, 32, 0xC8D8FF, LV_OPA_20);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);

    // Floating encouraging word toast (appears on tap!)
    lblToast_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblToast_, Theme::fontMedium(), 0);
    lv_obj_set_style_text_color(lblToast_, Theme::accentGold(), 0);
    lv_obj_set_style_opa(lblToast_, LV_OPA_TRANSP, 0);
    lv_label_set_text(lblToast_, "Sparkle!");
    lv_obj_align(lblToast_, LV_ALIGN_TOP_MID, 0, 14);

    // Interactive animated companion sprite (180x180 PSRAM RGBA)
    petImg_ = lv_img_create(card);
    lv_obj_set_size(petImg_, CompanionRenderer::SPRITE_SIZE, CompanionRenderer::SPRITE_SIZE);
    lv_obj_align(petImg_, LV_ALIGN_CENTER, 0, -16);
    lv_obj_clear_flag(petImg_, LV_OBJ_FLAG_CLICKABLE);

    // Luck Meter header row
    lv_obj_t* lblMeter = lv_label_create(card);
    lv_obj_set_style_text_font(lblMeter, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(lblMeter, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(lblMeter, LV_OPA_80, 0);
    lv_label_set_text(lblMeter, "Luck Meter");
    lv_obj_align(lblMeter, LV_ALIGN_BOTTOM_LEFT, 24, -44);

    lblLuckPct_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblLuckPct_, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(lblLuckPct_, Theme::accentGold(), 0);
    lv_label_set_text(lblLuckPct_, "25%");
    lv_obj_align(lblLuckPct_, LV_ALIGN_BOTTOM_RIGHT, -24, -44);

    // Glassmorphic Luck Meter bar
    luckBar_ = lv_bar_create(card);
    lv_obj_set_size(luckBar_, 268, 16);
    lv_obj_align(luckBar_, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_bar_set_range(luckBar_, 0, 100);
    lv_obj_set_style_radius(luckBar_, 8, LV_PART_MAIN);
    lv_obj_set_style_bg_color(luckBar_, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(luckBar_, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_border_color(luckBar_, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_border_width(luckBar_, 1, LV_PART_MAIN);
    lv_obj_set_style_border_opa(luckBar_, LV_OPA_30, LV_PART_MAIN);

    lv_obj_set_style_radius(luckBar_, 8, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(luckBar_, Theme::accentPink(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(luckBar_, Theme::accentGold(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(luckBar_, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(luckBar_, LV_OPA_COVER, LV_PART_INDICATOR);

    // Subtle gesture hint under card
    lblHint_ = lv_label_create(page);
    lv_obj_set_style_text_font(lblHint_, Theme::fontMicro(), 0);
    lv_obj_set_style_text_color(lblHint_, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(lblHint_, LV_OPA_60, 0);
    lv_label_set_text(lblHint_, "Tap  |  Rub to pet  |  Hold 1.5s for luck");
    lv_obj_align(lblHint_, LV_ALIGN_BOTTOM_MID, 0, -34);
}

// =============================================================================
// SCREEN 2: Daily Fortune Card
// =============================================================================
void CharmUI::buildScreenFortune() {
    lv_obj_t* page = lv_obj_create(pagesContainer_);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_pos(page, LCD_WIDTH, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    pageObj_[1] = page;

    lv_obj_t* card = lv_obj_create(page);
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, 316, 310);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 12);
    Theme::applyGlassCard(card, 32, 0xD6C4FF, LV_OPA_20);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* tag = lv_label_create(card);
    lv_obj_set_style_text_font(tag, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(tag, Theme::accentCyan(), 0);
    lv_label_set_text(tag, "DAILY LUCK TALISMAN");
    lv_obj_align(tag, LV_ALIGN_TOP_MID, 0, 26);

    lblFortScore_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblFortScore_, Theme::fontTitle(), 0);
    lv_obj_set_style_text_color(lblFortScore_, Theme::accentGold(), 0);
    lv_label_set_text(lblFortScore_, "98% Lucky");
    lv_obj_align(lblFortScore_, LV_ALIGN_TOP_MID, 0, 68);

    lblFortHead_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblFortHead_, Theme::fontPrimary(), 0);
    lv_obj_set_style_text_color(lblFortHead_, Theme::textPrimary(), 0);
    lv_label_set_text(lblFortHead_, "Surprise Treat");
    lv_obj_align(lblFortHead_, LV_ALIGN_CENTER, 0, 4);

    lblFortMsg_ = lv_label_create(card);
    lv_obj_set_width(lblFortMsg_, 264);
    lv_label_set_long_mode(lblFortMsg_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(lblFortMsg_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lblFortMsg_, Theme::fontSecondary(), 0);
    lv_obj_set_style_text_color(lblFortMsg_, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(lblFortMsg_, LV_OPA_80, 0);
    lv_label_set_text(lblFortMsg_, "A sweet surprise is coming your way today.");
    lv_obj_align(lblFortMsg_, LV_ALIGN_CENTER, 0, 64);

    lv_obj_t* prompt = lv_label_create(card);
    lv_obj_set_style_text_font(prompt, Theme::fontMicro(), 0);
    lv_obj_set_style_text_color(prompt, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(prompt, LV_OPA_60, 0);
    lv_label_set_text(prompt, "Hold 1.5s or shake to draw again");
    lv_obj_align(prompt, LV_ALIGN_BOTTOM_MID, 0, -22);
}

// =============================================================================
// SCREEN 3: Star Jar (Visual Counter of Collected Lucky Stars)
// =============================================================================
void CharmUI::buildScreenStarJar() {
    lv_obj_t* page = lv_obj_create(pagesContainer_);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_pos(page, LCD_WIDTH * 2, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    pageObj_[2] = page;

    lv_obj_t* card = lv_obj_create(page);
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, 316, 316);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 12);
    Theme::applyGlassCard(card, 32, 0xFFE6B8, LV_OPA_20);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* title = lv_label_create(card);
    lv_obj_set_style_text_font(title, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(title, Theme::accentGold(), 0);
    lv_label_set_text(title, "LUCKY STAR JAR");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    // Glass jar lid + body
    lv_obj_t* lid = lv_obj_create(card);
    lv_obj_remove_style_all(lid);
    lv_obj_set_size(lid, 96, 16);
    lv_obj_align(lid, LV_ALIGN_TOP_MID, 0, 48);
    Theme::applyGlassCard(lid, 8, 0xFFFFFF, LV_OPA_30);

    lv_obj_t* jar = lv_obj_create(card);
    lv_obj_remove_style_all(jar);
    lv_obj_set_size(jar, 176, 152);
    lv_obj_align(jar, LV_ALIGN_TOP_MID, 0, 62);
    Theme::applyGlassCard(jar, 28, 0xFFF3D1, LV_OPA_20);

    // 16 glowing collectible star tokens arranged cozy inside the jar
    static const int16_t STAR_XY[16][2] = {
        {26, 114}, {62, 118}, {98, 114}, {132, 116},
        {42,  92}, {80,  94}, {116, 90}, {142,  94},
        {28,  68}, {64,  70}, {102, 68}, {134,  70},
        {46,  44}, {84,  46}, {120, 44}, {82,   22}
    };
    static const uint32_t STAR_COL[4] = {0xFFE066, 0xFF9AC6, 0x8BE4FF, 0xFFFFFF};
    for (int i = 0; i < 16; ++i) {
        lv_obj_t* st = lv_label_create(jar);
        lv_obj_set_style_text_font(st, Theme::fontPrimary(), 0);
        lv_obj_set_style_text_color(st, lv_color_hex(STAR_COL[i % 4]), 0);
        lv_label_set_text(st, "*");
        lv_obj_set_pos(st, STAR_XY[i][0], STAR_XY[i][1]);
        jarStars_[i] = st;
    }

    lblStarTotal_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblStarTotal_, Theme::fontPrimary(), 0);
    lv_obj_set_style_text_color(lblStarTotal_, Theme::textPrimary(), 0);
    lv_label_set_text(lblStarTotal_, "3 Stars");
    lv_obj_align(lblStarTotal_, LV_ALIGN_BOTTOM_MID, 0, -44);

    lblStarRank_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblStarRank_, Theme::fontCaption(), 0);
    lv_obj_set_style_text_color(lblStarRank_, Theme::textMuted(), 0);
    lv_obj_set_style_text_opa(lblStarRank_, LV_OPA_80, 0);
    lv_label_set_text(lblStarRank_, "Rank: Stargazer");
    lv_obj_align(lblStarRank_, LV_ALIGN_BOTTOM_MID, 0, -20);
}

void CharmUI::buildLongPressRing() {
    chargeArc_ = lv_arc_create(root_);
    lv_obj_set_size(chargeArc_, 96, 96);
    lv_arc_set_rotation(chargeArc_, 270);
    lv_arc_set_bg_angles(chargeArc_, 0, 360);
    lv_arc_set_range(chargeArc_, 0, 100);
    lv_arc_set_value(chargeArc_, 0);
    lv_obj_remove_style(chargeArc_, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(chargeArc_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_color(chargeArc_, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(chargeArc_, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_arc_width(chargeArc_, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_color(chargeArc_, Theme::accentGold(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(chargeArc_, 7, LV_PART_INDICATOR);
    lv_obj_add_flag(chargeArc_, LV_OBJ_FLAG_HIDDEN);
}

void CharmUI::buildPageDots() {
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* d = lv_obj_create(root_);
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, 8, 8);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_align(d, LV_ALIGN_BOTTOM_MID, (i - 1) * 18, -14);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
        dotObj_[i] = d;
    }
}

void CharmUI::updatePageDots() {
    for (int i = 0; i < 3; ++i) {
        bool active = (i == (int)activeScreen_);
        lv_obj_set_size(dotObj_[i], active ? 18 : 7, 7);
        lv_obj_set_style_bg_color(dotObj_[i], active ? Theme::accentGold() : lv_color_hex(0xB8C4E0), 0);
        lv_obj_set_style_bg_opa(dotObj_[i], active ? LV_OPA_COVER : LV_OPA_40, 0);
    }
}

bool CharmUI::isPointOnCharacter(int16_t x, int16_t y) const {
    if (activeScreen_ != CharmScreen::COMPANION) return false;
    int cx = LCD_WIDTH / 2;
    int cy = LCD_HEIGHT / 2 - 4;
    int dx = x - cx, dy = y - cy;
    return (dx * dx + dy * dy) <= (95 * 95);
}

void CharmUI::switchScreen(CharmScreen target, int dir) {
    (void)dir;
    activeScreen_ = target;
    int32_t targetX = -(int32_t)target * LCD_WIDTH;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, pagesContainer_);
    lv_anim_set_values(&a, lv_obj_get_x(pagesContainer_), targetX);
    lv_anim_set_time(&a, 240);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, animSetX);
    lv_anim_start(&a);

    updatePageDots();
}

void CharmUI::cycleCompanion() {
    save_->companionId = (save_->companionId + 1) % (uint8_t)CompanionType::COUNT;
    CharmStorage::save(*save_);

    CompanionType ct = (CompanionType)save_->companionId;
    lv_label_set_text(lblCompName_, CompanionRenderer::name(ct));
    particles_.spawnBurst(LCD_WIDTH / 2, LCD_HEIGHT / 2, 14, CompanionRenderer::glowHex(ct));
    showFloatingWord(CompanionRenderer::name(ct), CompanionRenderer::glowHex(ct));
    happyTimer_ = 1.0f;
    HwHooks::playChime(ChimeType::COMPANION_SWAP);
}

void CharmUI::showFloatingWord(const char* word, uint32_t colorHex) {
    lv_label_set_text(lblToast_, word);
    lv_obj_set_style_text_color(lblToast_, lv_color_hex(colorHex), 0);
    toastTimer_ = 1.25f;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, lblToast_);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_time(&a, 140);
    lv_anim_set_exec_cb(&a, animSetOpa);
    lv_anim_start(&a);
}

void CharmUI::triggerTapReaction(int16_t tx, int16_t ty) {
    happyTimer_ = 1.15f;
    uint32_t glow = CompanionRenderer::glowHex((CompanionType)save_->companionId);
    particles_.spawnBurst(tx, ty, 12, glow);

    const char* word = TAP_WORDS[tapWordIdx_ % NUM_TAP_WORDS];
    tapWordIdx_++;
    showFloatingWord(word, glow);

    // Snappy spring-jump animation on the companion sprite (<50ms response!)
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, petImg_);
    lv_anim_set_values(&a, 59, 34);
    lv_anim_set_time(&a, 140);
    lv_anim_set_playback_time(&a, 180);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, animSetY);
    lv_anim_start(&a);

    HwHooks::playChime(ChimeType::TAP_SPARKLE);
}

void CharmUI::triggerDailyLuckDraw() {
    save_->fortuneScore = (uint8_t)(82 + (esp_random() % 19)); // 82%..100%
    save_->fortuneIdx = (uint8_t)((save_->fortuneIdx + 1 + (esp_random() % (NUM_DAILY_FORTUNES - 1))) % NUM_DAILY_FORTUNES);
    save_->starCount++;
    CharmStorage::save(*save_);

    refreshFortuneCard();
    refreshStarJar();
    particles_.spawnBurst(LCD_WIDTH / 2, LCD_HEIGHT / 2, 18, DAILY_FORTUNES[save_->fortuneIdx].accentHex);
    switchScreen(CharmScreen::FORTUNE, 1);
    HwHooks::playChime(ChimeType::FORTUNE_DRAW);
}

void CharmUI::refreshFortuneCard() {
    const DailyFortune& f = DAILY_FORTUNES[save_->fortuneIdx % NUM_DAILY_FORTUNES];
    char scoreBuf[24];
    snprintf(scoreBuf, sizeof(scoreBuf), "%u%% Lucky", save_->fortuneScore);
    lv_label_set_text(lblFortScore_, scoreBuf);
    lv_obj_set_style_text_color(lblFortScore_, lv_color_hex(f.accentHex), 0);
    lv_label_set_text(lblFortHead_, f.headline);
    lv_label_set_text(lblFortMsg_, f.message);
}

void CharmUI::refreshStarJar() {
    char buf[24];
    snprintf(buf, sizeof(buf), "%u %s", save_->starCount, (save_->starCount == 1) ? "Star" : "Stars");
    lv_label_set_text(lblStarTotal_, buf);

    const char* rank = (save_->starCount < 5)  ? "Rank: Stargazer" :
                       (save_->starCount < 15) ? "Rank: Wishkeeper" :
                       (save_->starCount < 35) ? "Rank: Luck Weaver" : "Rank: Celestial";
    lv_label_set_text(lblStarRank_, rank);

    int visible = min(16, (int)save_->starCount);
    for (int i = 0; i < 16; ++i) {
        if (i < visible) lv_obj_clear_flag(jarStars_[i], LV_OBJ_FLAG_HIDDEN);
        else             lv_obj_add_flag(jarStars_[i], LV_OBJ_FLAG_HIDDEN);
    }
}

void CharmUI::refreshLuckMeter() {
    lv_bar_set_value(luckBar_, save_->luckMeter, LV_ANIM_ON);
    char buf[8];
    snprintf(buf, sizeof(buf), "%u%%", save_->luckMeter);
    lv_label_set_text(lblLuckPct_, buf);
}

void CharmUI::handleGestures(float dt, const TouchState& touch) {
    // 1. Touch press start
    if (touch.justPressed) {
        touchStartedOnPet_ = isPointOnCharacter(touch.x, touch.y);
        wasDragged_ = false;
        longPressTimer_ = 0.0f;
        longPressCharged_ = false;
        longPressActive_ = !touchStartedOnPet_;
    }

    // 2. While touching: rub-to-pet OR long-press 1.5s charge ring
    if (touch.touching) {
        int moveDist = abs(touch.x - touch.startX) + abs(touch.y - touch.startY);
        if (moveDist > 18) wasDragged_ = true;

        // Rub / Drag on character -> Petting state + glowing stardust + Luck Meter fill!
        if (touchStartedOnPet_ && activeScreen_ == CharmScreen::COMPANION) {
            int stepMove = abs(touch.dx) + abs(touch.dy);
            if (stepMove > 2) {
                pettedTimer_ = 0.65f;
                petAccum_ += stepMove * 0.16f;
                particles_.spawnStardust(touch.x, touch.y, 0xFFD66B);

                if (petAccum_ >= 1.0f) {
                    int gain = (int)petAccum_;
                    petAccum_ -= gain;
                    int nextMeter = (int)save_->luckMeter + gain;
                    if (nextMeter >= 100) {
                        save_->luckMeter = 0;
                        save_->starCount++;
                        CharmStorage::save(*save_);
                        refreshStarJar();
                        particles_.spawnBurst(LCD_WIDTH / 2, LCD_HEIGHT / 2, 16, 0xFFD66B);
                        showFloatingWord("+1 Lucky Star!", 0xFFD66B);
                        HwHooks::playChime(ChimeType::STAR_COLLECTED);
                    } else {
                        save_->luckMeter = (uint8_t)nextMeter;
                    }
                    refreshLuckMeter();
                }
            }
        }

        // Long press (1.5s on background without dragging) -> Glowing charge ring!
        if (longPressActive_ && !wasDragged_) {
            longPressTimer_ += dt;
            if (longPressTimer_ >= 0.22f) {
                int pct = (int)constrain(((longPressTimer_ - 0.22f) / 1.28f) * 100.0f, 0.0f, 100.0f);
                lv_obj_set_pos(chargeArc_, touch.x - 48, touch.y - 48);
                lv_arc_set_value(chargeArc_, pct);
                lv_obj_clear_flag(chargeArc_, LV_OBJ_FLAG_HIDDEN);
                if (pct >= 100 && !longPressCharged_) {
                    longPressCharged_ = true;
                    particles_.spawnBurst(touch.x, touch.y, 10, 0xFFD66B);
                }
            }
        } else {
            lv_obj_add_flag(chargeArc_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // 3. Touch release: resolve swipe, charged long press, tap on pet, or double-tap blank space
    if (touch.justReleased) {
        lv_obj_add_flag(chargeArc_, LV_OBJ_FLAG_HIDDEN);

        if (longPressCharged_) {
            longPressCharged_ = false;
            triggerDailyLuckDraw();
            return;
        }

        if (touch.swipeDir != 0) {
            int cur = (int)activeScreen_;
            int next = (cur + (touch.swipeDir < 0 ? 1 : -1) + (int)CharmScreen::COUNT) % (int)CharmScreen::COUNT;
            switchScreen((CharmScreen)next, touch.swipeDir);
            return;
        }

        if (!wasDragged_) {
            if (touchStartedOnPet_) {
                triggerTapReaction(touch.x, touch.y);
            } else if (activeScreen_ == CharmScreen::COMPANION) {
                // Double tap on blank space cycles companion!
                uint32_t now = millis();
                if (now - lastBlankTapMs_ < 380) {
                    lastBlankTapMs_ = 0;
                    cycleCompanion();
                } else {
                    lastBlankTapMs_ = now;
                }
            }
        }
        longPressActive_ = false;
    }
}

void CharmUI::update(float dt, const TouchState& touch, const RtcTime& rtc,
                     const BatteryState& bat, bool isDimmed, bool bootBtn) {
    animTime_ += dt;

    // BOOT button also cycles screens cleanly
    if (bootBtn) {
        int next = ((int)activeScreen_ + 1) % (int)CharmScreen::COUNT;
        switchScreen((CharmScreen)next, -1);
    }

    handleGestures(dt, touch);

    // Update 45-60 FPS particle system
    particles_.update(dt);

    // Fade out floating tap word smoothly
    if (toastTimer_ > 0.0f) {
        toastTimer_ -= dt;
        if (toastTimer_ <= 0.0f) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, lblToast_);
            lv_anim_set_values(&a, 255, 0);
            lv_anim_set_time(&a, 260);
            lv_anim_set_exec_cb(&a, animSetOpa);
            lv_anim_start(&a);
        }
    }

    // Mood state machine
    if (happyTimer_ > 0.0f) happyTimer_ -= dt;
    if (pettedTimer_ > 0.0f) pettedTimer_ -= dt;

    if (pettedTimer_ > 0.0f) {
        mood_ = CompanionMood::PETTED;
    } else if (happyTimer_ > 0.0f) {
        mood_ = CompanionMood::HAPPY;
    } else if (isDimmed) {
        mood_ = CompanionMood::SLEEPY;
    } else {
        mood_ = CompanionMood::IDLE;
    }

    // Update character sprite at 20 FPS (50ms) when Companion View is visible
    spriteAccum_ += dt;
    if (activeScreen_ == CharmScreen::COMPANION && spriteAccum_ >= 0.05f) {
        spriteAccum_ = 0.0f;
        compRenderer_.renderFrame((CompanionType)save_->companionId, mood_, animTime_);
        lv_obj_invalidate(petImg_);
    }

    // Update top status clock & battery once per second
    uint32_t nowMs = millis();
    if (nowMs - lastClockUpdateMs_ >= 1000) {
        lastClockUpdateMs_ = nowMs;
        char tBuf[8];
        snprintf(tBuf, sizeof(tBuf), "%02u:%02u", rtc.hour, rtc.minute);
        lv_label_set_text(lblTime_, tBuf);

        char bBuf[8];
        snprintf(bBuf, sizeof(bBuf), "%d%%", bat.percent);
        lv_label_set_text(lblBat_, bBuf);
    }
}
