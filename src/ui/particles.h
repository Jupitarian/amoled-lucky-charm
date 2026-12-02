#pragma once
#include <lvgl.h>
#include <stdint.h>

// Lightweight 45-60 FPS LVGL particle pool for tap star bursts, petting stardust,
// and ambient twinkling background stars.
class ParticleSystem {
public:
    void begin(lv_obj_t* parent);
    void spawnBurst(int16_t x, int16_t y, int count, uint32_t primaryHex);
    void spawnStardust(int16_t x, int16_t y, uint32_t colorHex);
    void update(float dt);

private:
    struct Particle {
        lv_obj_t* obj = nullptr;
        float x = 0, y = 0;
        float vx = 0, vy = 0;
        float life = 0, maxLife = 1.0f;
        float phase = 0;
        bool ambient = false;
    };

    static constexpr int AMBIENT_COUNT = 10;
    static constexpr int BURST_COUNT   = 18;
    static constexpr int TOTAL_COUNT   = AMBIENT_COUNT + BURST_COUNT;

    Particle pool_[TOTAL_COUNT];
    float time_ = 0.0f;
};
