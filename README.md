# Cozy Digital Lucky Charm (LVGL 8.3 · Waveshare ESP32-S3 1.8" AMOLED)

An interactive, pocket-sized digital lucky charm & virtual pet talisman for the **Waveshare ESP32-S3 1.8" AMOLED Touch Display** (`368×448`) built with **LVGL 8.3**, simulated AMOLED glassmorphism (zero real-time Gaussian blur), 3 switchable kawaii companions, NVS persistence, and light-sleep power management.

## Project Structure

```text
amoled-lucky-charm/
├── platformio.ini              # ESP32-S3R8 (16MB Flash, 8MB OPI PSRAM) + LVGL 8.3 + Arduino_GFX
├── include/
│   └── lv_conf.h               # LVGL 8.3 config (PSRAM buffers, 4-bit fonts 12–28px, 60Hz tick)
├── src/
│   ├── main.cpp                # Setup, 60 FPS LVGL loop, power mgr, Serial RTC sync
│   ├── hal/
│   │   ├── board_config.h      # Waveshare 1.8" V1/V2 pinout & display constants
│   │   ├── board_hw.h/.cpp     # TCA9554, V1/V2 auto-detect (SH8601/CO5300), Touch, IMU, RTC, PMIC
│   │   └── lvgl_port.h/.cpp    # LVGL display driver (PSRAM double buffers + even-pixel rounder_cb)
│   ├── sys/
│   │   ├── storage.h/.cpp      # NVS persistence (companion, star jar count, luck meter, fortune)
│   │   ├── power_mgr.h/.cpp    # 15s auto-dim + 30s light sleep (wake on touch GPIO21 / BOOT GPIO0)
│   │   └── hw_hooks.h/.cpp     # Clean hooks for haptic/piezo chimes & IMU shake-to-reroll
│   ├── assets/
│   │   ├── companions.h/.cpp   # Shiba Puppy, Calico Cat, Lucky Star Spirit (swappable sprite interface)
│   │   └── fortunes.h          # Daily luck draws & encouraging tap words
│   └── ui/
│       ├── theme.h             # Midnight/black glassmorphic palette, borders & typography aliases
│       ├── particles.h/.cpp    # 45–60 FPS mini star bursts, petting stardust, ambient twinkles
│       └── charm_ui.h/.cpp     # 3 glassmorphic screens + all 5 touch gestures
├── scripts/
│   └── merge_bin.py            # Generates single-file firmware_merged.bin at 0x0
└── releases/
    └── firmware_merged.bin     # Ready-to-flash 0x0 binary for ESPTool JS / esptool
```

## Companions & Screens

- **3 Switchable Companions** *(double-tap blank space to cycle)*:
  1. **Mochi Shiba** — Tail wag (idle), bounce + sparkles (tap), heart eyes (petted), Zzz (sleepy)
  2. **Yuzu Calico** — Blink/knead (idle), batting at a glowing star (tap), happy eyes (petted), purring + Zzz (sleepy)
  3. **Lumi Star** — Twinkling halo (idle), shooting star arc (tap), happy glow (petted), dreamy Zzz (sleepy)
- **3 Glassmorphic Screens** *(swipe left/right or press `BOOT`)*:
  1. **Companion View** — Interactive pet, floating tap words, glassmorphic **Luck Meter** bar.
  2. **Daily Fortune Card** — Today's luck score (e.g. `98% Lucky`) and fortune message.
  3. **Star Jar** — Visual glass jar filling with collected lucky stars & milestone rank.

## Touch Gestures

| Gesture | Action |
| :--- | :--- |
| **Single Tap (on pet)** | Pet jumps, emits 12 mini star particles, flashes encouraging word (*"Sparkle!"*, *"Good vibes!"*) |
| **Rub / Drag (on pet)** | Enters petting state, emits stardust trail, fills **Luck Meter** (100% = `+1 Lucky Star` saved to NVS) |
| **Long Press (1.5s background)** | Charges a glowing ring around your finger → triggers a **Daily Luck Draw** |
| **Swipe Left / Right** | Smoothly slides between Companion View, Daily Fortune Card, and Star Jar |
| **Double Tap (blank space)** | Cycles companion (Shiba Puppy → Calico Cat → Lucky Star Spirit) |
| **Shake Board (IMU)** | Rerolls the Daily Fortune via onboard `QMI8658` |

## Flashing Over USB-C

1. Download `releases/firmware_merged.bin` from this repo.
2. Open [Espressif ESPTool JS](https://espressif.github.io/esptool-js/) in Chrome/Edge.
3. Leave `WebUSB (CH340)` **unchecked** → click **Connect** → pick **USB JTAG/serial debug unit**.
4. Set Flash Address to **`0x0`**, choose `firmware_merged.bin`, click **Program**, then unplug & replug USB-C.

*(Or via PlatformIO: `pio run -t upload`.)*

## Syncing the Clock

Open Serial Monitor at `115200` baud and send `TIME 14:35:00` to update the onboard `PCF85063` RTC.
