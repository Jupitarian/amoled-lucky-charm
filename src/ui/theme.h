#pragma once
#include <lvgl.h>

// =============================================================================
// Cozy Midnight Glassmorphism Theme (AMOLED-Optimized, Zero Gaussian Blur)
// =============================================================================

namespace Theme {
    // Deep AMOLED-friendly dark palette
    static inline lv_color_t bgBlack()      { return lv_color_hex(0x000000); }
    static inline lv_color_t bgMidnight()   { return lv_color_hex(0x080A18); }
    static inline lv_color_t bgViolet()     { return lv_color_hex(0x130E24); }

    // Pastel glow & accent colors
    static inline lv_color_t accentGold()   { return lv_color_hex(0xFFD66B); }
    static inline lv_color_t accentPink()   { return lv_color_hex(0xFF9AC6); }
    static inline lv_color_t accentCyan()   { return lv_color_hex(0x88E2FF); }
    static inline lv_color_t accentViolet() { return lv_color_hex(0xC299FF); }
    static inline lv_color_t textPrimary()  { return lv_color_hex(0xFFFFFF); }
    static inline lv_color_t textMuted()    { return lv_color_hex(0xC9D2E8); }

    // Typography hierarchy (4-bit anti-aliased LVGL fonts; swap easily for Quicksand/Nunito)
    static inline const lv_font_t* fontTitle()     { return &lv_font_montserrat_28; }
    static inline const lv_font_t* fontPrimary()   { return &lv_font_montserrat_24; }
    static inline const lv_font_t* fontMedium()    { return &lv_font_montserrat_20; }
    static inline const lv_font_t* fontSecondary() { return &lv_font_montserrat_16; }
    static inline const lv_font_t* fontCaption()   { return &lv_font_montserrat_14; }
    static inline const lv_font_t* fontMicro()     { return &lv_font_montserrat_12; }

    // Apply simulated AMOLED glassmorphism: translucent pastel/white fill (18-24%)
    // + crisp 1px inner border (35% white) + rounded corners
    static inline void applyGlassCard(lv_obj_t* obj, lv_coord_t radius = 28,
                                      uint32_t tintHex = 0xD8E2FF, lv_opa_t bgOpa = LV_OPA_20) {
        lv_obj_set_style_bg_color(obj, lv_color_hex(tintHex), 0);
        lv_obj_set_style_bg_opa(obj, bgOpa, 0);
        lv_obj_set_style_border_color(obj, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_40, 0);
        lv_obj_set_style_radius(obj, radius, 0);
        lv_obj_set_style_shadow_width(obj, 0, 0); // Zero real-time blur for 60 FPS!
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    }
}
