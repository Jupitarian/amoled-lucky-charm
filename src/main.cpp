#include <Arduino.h>
#include <esp_heap_caps.h>
#include "board_config.h"
#include "board_hw.h"
#include "renderer3d.h"
#include "charm_app.h"

static BoardHW hw;
static Renderer3D renderer;
static CharmApp app;

// Double-buffered 368x448 RGB565 framebuffers in 8MB OPI PSRAM
static uint16_t* fb[2] = {nullptr, nullptr};
static volatile int flushBufIdx = -1;
static SemaphoreHandle_t semReadyToFlush = nullptr;
static SemaphoreHandle_t semFlushDone = nullptr;

static TouchState touchState;
static ImuState imuState;
static RtcTime rtcTime;
static BatteryState batState;

static uint8_t currentBrightness = 220;
static uint32_t lastSlowPollMs = 0;
static uint32_t lastFrameUs = 0;
static uint32_t fpsCounter = 0;
static uint32_t lastFpsLogMs = 0;

// Dedicated Core 0 task: streams finished framebuffer over QSPI DMA
// while Core 1 computes physics and renders the next frame at 60 FPS!
static void displayFlushTask(void* param) {
    (void)param;
    while (true) {
        if (xSemaphoreTake(semReadyToFlush, portMAX_DELAY) == pdTRUE) {
            int idx = flushBufIdx;
            if (idx >= 0 && idx < 2) {
                hw.flushFramebuffer(fb[idx]);
            }
            xSemaphoreGive(semFlushDone);
        }
    }
}

// Optional USB Serial command: "TIME HH:MM:SS" to sync the onboard RTC
static void handleSerialCommands() {
    if (!Serial.available()) return;
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.startsWith("TIME ")) {
        int hh = 0, mm = 0, ss = 0;
        if (sscanf(line.c_str() + 5, "%d:%d:%d", &hh, &mm, &ss) == 3) {
            hw.setRtc((uint8_t)constrain(hh, 0, 23),
                      (uint8_t)constrain(mm, 0, 59),
                      (uint8_t)constrain(ss, 0, 59));
            Serial.printf("[RTC] Time updated to %02d:%02d:%02d\n", hh, mm, ss);
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(250);
    Serial.println("\n=== AMOLED 3D Lucky Charm (60 FPS) ===");

    if (!hw.begin()) {
        Serial.println("[ERR] Hardware init failed!");
        while (true) delay(1000);
    }

    // Allocate two 368x448x2 = 329,728 byte framebuffers in OPI PSRAM
    size_t fbBytes = LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t);
    fb[0] = (uint16_t*)heap_caps_malloc(fbBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    fb[1] = (uint16_t*)heap_caps_malloc(fbBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!fb[0] || !fb[1]) {
        Serial.println("[ERR] Failed to allocate PSRAM framebuffers!");
        while (true) delay(1000);
    }

    renderer.begin();
    app.begin(&renderer);

    hw.readRtc(rtcTime);
    hw.readBattery(batState);

    semReadyToFlush = xSemaphoreCreateBinary();
    semFlushDone = xSemaphoreCreateBinary();
    xSemaphoreGive(semFlushDone); // Initially idle

    // Pin QSPI display flush task to Core 0 (Arduino loop runs on Core 1)
    xTaskCreatePinnedToCore(displayFlushTask, "qspi_flush", 4096, nullptr, 2, nullptr, 0);

    lastFrameUs = micros();
    lastFpsLogMs = millis();
    Serial.println("[OK] Running at 60 FPS! Send 'TIME HH:MM:SS' over Serial to set clock.");
}

void loop() {
    static int drawBufIdx = 0;

    uint32_t nowUs = micros();
    float dt = (nowUs - lastFrameUs) * 1e-6f;
    lastFrameUs = nowUs;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f)  dt = 0.05f;

    // 1. Poll fast inputs every frame (touch, IMU, BOOT button)
    hw.pollTouch(touchState);
    hw.pollImu(imuState);
    bool bootBtn = hw.bootButtonPressed();

    // 2. Poll slower sensors once per second (RTC, Battery, Serial)
    uint32_t nowMs = millis();
    if (nowMs - lastSlowPollMs >= 1000) {
        lastSlowPollMs = nowMs;
        hw.readRtc(rtcTime);
        hw.readBattery(batState);
        handleSerialCommands();
    }

    // 3. Step 60 FPS physics & animations
    app.update(dt, touchState, imuState, rtcTime, batState, bootBtn);

    // 4. Render into current back framebuffer (Core 1)
    app.render(fb[drawBufIdx], rtcTime, batState);

    // 5. Wait for previous QSPI DMA transfer (Core 0) to complete, then swap!
    xSemaphoreTake(semFlushDone, portMAX_DELAY);

    // Smooth brightness transitions (safe between frames)
    uint8_t targetBri = app.desiredBrightness();
    if (currentBrightness != targetBri) {
        int diff = (int)targetBri - (int)currentBrightness;
        int step = constrain(diff, -8, 8);
        currentBrightness = (uint8_t)((int)currentBrightness + step);
        hw.setBrightness(currentBrightness);
    }

    flushBufIdx = drawBufIdx;
    drawBufIdx ^= 1;
    xSemaphoreGive(semReadyToFlush);

    // 6. FPS telemetry (logged every 5s on USB Serial)
    fpsCounter++;
    if (nowMs - lastFpsLogMs >= 5000) {
        float fps = (fpsCounter * 1000.0f) / (nowMs - lastFpsLogMs);
        Serial.printf("[PERF] %.1f FPS | Bat %d%% | %02u:%02u:%02u\n",
                      fps, batState.percent, rtcTime.hour, rtcTime.minute, rtcTime.second);
        fpsCounter = 0;
        lastFpsLogMs = nowMs;
    }

    // Pace to 60 FPS cap if frame finished early
    uint32_t frameElapsedUs = micros() - nowUs;
    if (frameElapsedUs < FRAME_BUDGET_US) {
        uint32_t remainMs = (FRAME_BUDGET_US - frameElapsedUs) / 1000;
        if (remainMs > 0) delay(remainMs);
    }
}
