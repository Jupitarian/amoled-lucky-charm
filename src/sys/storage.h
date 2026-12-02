#pragma once
#include <stdint.h>

struct CharmSaveData {
    uint8_t companionId = 0;   // 0=Shiba Puppy, 1=Calico Cat, 2=Lucky Star Spirit
    uint16_t starCount  = 3;   // Total collected lucky stars in Star Jar
    uint8_t luckMeter   = 25;  // 0..100 current petting luck meter
    uint8_t fortuneScore = 94; // 75..100 daily luck percentage
    uint8_t fortuneIdx  = 0;   // Index into FORTUNES table
};

namespace CharmStorage {
    void begin(CharmSaveData& outData);
    void save(const CharmSaveData& data);
}
