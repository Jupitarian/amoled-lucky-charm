#include "particles.h"
#include "../hal/board_config.h"
#include <Arduino.h>
#include <math.h>

static inline float randf(float lo, float hi) {
    return lo + ((float)random(0, 10000) / 10000.0f) * (hi - lo);
}

void ParticleSystem::begin(lv_obj_t* parent) {
    static const uint32_t PALETTE[4] = {0xFFE07D, 0xFFA6D2, 0x8CE6FF, 0xFFFFFF};

    for (int i = 0; i < TOTAL_COUNT; ++i) {
        bool amb = (i < AMBIENT_COUNT);
        lv_obj_t* dot = lv_obj_create(parent);
        lv_obj_remove_style_all(dot);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        int sz = amb ? (4 + (i % 3) * 2) : (6 + (i % 3) * 2);
        lv_obj_set_size(dot, sz, sz);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(PALETTE[i % 4]), 0);
        lv_obj_set_style_bg_opa(dot, amb ? LV_OPA_50 : LV_OPA_TRANSP, 0);

        pool_[i].obj = dot;
        pool_[i].ambient = amb;
        pool_[i].phase = randf(0.0f, 6.283f);

        if (amb) {
            pool_[i].x = randf(26, LCD_WIDTH - 26);
            pool_[i].y = randf(30, LCD_HEIGHT - 30);
            pool_[i].vx = randf(-5.0f, 5.0f);
            pool_[i].vy = randf(-10.0f, -3.0f);
            pool_[i].life = 1.0f;
            lv_obj_set_pos(dot, (lv_coord_t)pool_[i].x, (lv_coord_t)pool_[i].y);
        } else {
            pool_[i].life = 0.0f;
            lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void ParticleSystem::spawnBurst(int16_t x, int16_t y, int count, uint32_t primaryHex) {
    int spawned = 0;
    for (int i = AMBIENT_COUNT; i < TOTAL_COUNT && spawned < count; ++i) {
        if (pool_[i].life <= 0.01f) {
            float ang = randf(0.0f, 6.28318f);
            float spd = randf(70.0f, 210.0f);
            pool_[i].x = x + randf(-8.0f, 8.0f);
            pool_[i].y = y + randf(-8.0f, 8.0f);
            pool_[i].vx = cosf(ang) * spd;
            pool_[i].vy = sinf(ang) * spd - 35.0f;
            pool_[i].maxLife = randf(0.38f, 0.72f);
            pool_[i].life = pool_[i].maxLife;

            uint32_t col = (spawned % 3 == 0) ? 0xFFFFFF : primaryHex;
            lv_obj_set_style_bg_color(pool_[i].obj, lv_color_hex(col), 0);
            lv_obj_set_pos(pool_[i].obj, (lv_coord_t)pool_[i].x, (lv_coord_t)pool_[i].y);
            lv_obj_clear_flag(pool_[i].obj, LV_OBJ_FLAG_HIDDEN);
            spawned++;
        }
    }
}

void ParticleSystem::spawnStardust(int16_t x, int16_t y, uint32_t colorHex) {
    spawnBurst(x, y, 2, colorHex);
}

void ParticleSystem::update(float dt) {
    time_ += dt;
    for (int i = 0; i < TOTAL_COUNT; ++i) {
        Particle& p = pool_[i];
        if (!p.obj) continue;

        if (p.ambient) {
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            if (p.y < 16) p.y = LCD_HEIGHT - 16;
            if (p.x < 16) p.x = LCD_WIDTH - 16;
            if (p.x > LCD_WIDTH - 16) p.x = 16;
            float tw = 0.35f + 0.65f * (0.5f + 0.5f * sinf(time_ * 3.2f + p.phase));
            lv_obj_set_pos(p.obj, (lv_coord_t)p.x, (lv_coord_t)p.y);
            lv_obj_set_style_bg_opa(p.obj, (lv_opa_t)(tw * 190.0f), 0);
        } else if (p.life > 0.0f) {
            p.life -= dt;
            if (p.life <= 0.0f) {
                p.life = 0.0f;
                lv_obj_add_flag(p.obj, LV_OBJ_FLAG_HIDDEN);
            } else {
                p.x += p.vx * dt;
                p.y += p.vy * dt;
                p.vy += 220.0f * dt; // Soft gravity arc
                p.vx *= 0.96f;
                float t = p.life / p.maxLife;
                lv_obj_set_pos(p.obj, (lv_coord_t)p.x, (lv_coord_t)p.y);
                lv_obj_set_style_bg_opa(p.obj, (lv_opa_t)(t * 255.0f), 0);
            }
        }
    }
}
