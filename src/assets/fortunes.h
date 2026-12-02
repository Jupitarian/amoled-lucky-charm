#pragma once
#include <stdint.h>

struct DailyFortune {
    const char* headline;
    const char* message;
    uint32_t accentHex;
};

static const DailyFortune DAILY_FORTUNES[] = {
    {"Surprise Treat",  "A sweet surprise is coming your way today.",   0xFFD56B},
    {"Golden Hour",     "Good news arrives right when you least expect.",0xFF9EC4},
    {"Star Alignment",  "Follow your curiosity—it leads to magic.",     0x8BE4FF},
    {"Cozy Magic",      "A small kindness multiplies your luck x10.",   0xC79BFF},
    {"Bright Spark",    "Your next bold idea has extra sparkle behind it.",0x7FFFD4},
    {"Serendipity",     "A happy coincidence will make you smile.",     0xFFB870},
    {"Lucky Breeze",    "Everything flows smoothly—trust your timing.", 0xFFE38A}
};
static constexpr int NUM_DAILY_FORTUNES = sizeof(DAILY_FORTUNES) / sizeof(DAILY_FORTUNES[0]);

static const char* const TAP_WORDS[] = {
    "Sparkle!",
    "Good vibes!",
    "Lucky you!",
    "So cozy!",
    "Pure magic!",
    "Yay!"
};
static constexpr int NUM_TAP_WORDS = sizeof(TAP_WORDS) / sizeof(TAP_WORDS[0]);
