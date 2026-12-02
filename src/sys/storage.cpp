#include "storage.h"
#include <Preferences.h>

namespace {
    Preferences s_prefs;
    constexpr const char* NS = "luckycharm";
}

void CharmStorage::begin(CharmSaveData& outData) {
    if (!s_prefs.begin(NS, false)) {
        return;
    }
    outData.companionId  = s_prefs.getUChar("comp", 0) % 3;
    outData.starCount    = s_prefs.getUShort("stars", 3);
    outData.luckMeter    = s_prefs.getUChar("meter", 25);
    outData.fortuneScore = s_prefs.getUChar("fscore", 94);
    outData.fortuneIdx   = s_prefs.getUChar("fidx", 0);
    s_prefs.end();
}

void CharmStorage::save(const CharmSaveData& data) {
    if (!s_prefs.begin(NS, false)) {
        return;
    }
    s_prefs.putUChar("comp", data.companionId);
    s_prefs.putUShort("stars", data.starCount);
    s_prefs.putUChar("meter", data.luckMeter);
    s_prefs.putUChar("fscore", data.fortuneScore);
    s_prefs.putUChar("fidx", data.fortuneIdx);
    s_prefs.end();
}
