# AMOLED 3D Lucky Charm (60 FPS)

An interactive, 60 FPS **3D Lucky Charm** for the **Waveshare ESP32-S3 1.8" AMOLED Touch Display** (`368×448`) featuring a glossy 3D clay emoji that **playfully escapes your touch**, modern glassmorphic clock & fortune cards, twinkling sparkles, and IMU shake/tilt reactions.

## Features

- **Touch-Escape Physics (60 FPS):** Tap or chase the 3D charm and it squishes, reacts with a startled look, dodges away with bouncy spring physics + sparkle bursts, and giggles after escaping. Chase it 5 times in a row for a **Lucky Star** combo!
- **3D Clay Emoji & Glassmorphic UI:** Procedurally Phong-shaded 3D glossy clay sprites baked into PSRAM at boot (heart eyes, startled, giggle, lucky star, sleepy) with frosted translucent glass pills and pure-black AMOLED contrast.
- **3 Interactive Modes** (swipe left/right or press the side `BOOT` button):
  1. **Charm Mode:** Full playful 3D escaping charm + floating glassmorphic clock & battery pill.
  2. **Glass Clock Mode:** Large modern geometric digital clock, date, battery %, and a mini peeking charm below that still dodges taps.
  3. **Fortune (*Omikuji*) Mode:** **Shake the board** anytime (or swipe to page 3 and tap) for a golden sparkle explosion and a fresh daily blessing!
- **IMU Tilt Parallax:** Tilting the charm gently shifts the 3D eyes and floating sparkles via the onboard `QMI8658` 6-axis IMU.
- **V1 & V2 Hardware Auto-Detect:** Automatically probes I2C at boot and supports both:
  - **V1:** `SH8601` AMOLED + `FT3168` touch (`0x38`)
  - **V2:** `CO5300` AMOLED (16-col offset) + `CST820` touch (`0x15`)
- **Dual-Core 60 FPS Pipeline:** Core 1 renders physics + 3D sprites into double-buffered PSRAM framebuffers while Core 0 streams completed frames over 80 MHz QSPI DMA.

---

## Flashing Over USB-C

### Option 1: PlatformIO (Recommended for tweaking code)

1. Install [VS Code](https://code.visualstudio.com/) + the **PlatformIO IDE** extension (or `pip install platformio`).
2. Clone this repo and open the folder:
   ```bash
   git clone https://github.com/Jupitarian/amoled-lucky-charm.git
   cd amoled-lucky-charm
   ```
3. Plug your **Waveshare ESP32-S3 1.8" AMOLED** into your computer via **USB-C**.
4. Build and flash:
   ```bash
   pio run -t upload
   ```
   *(If the board doesn't enter upload mode automatically, hold the side **BOOT** button while plugging in USB-C, then release and run `pio run -t upload`.)*

### Option 2: Zero-Install Browser Flasher (Single `.bin`)

If a pre-built `firmware_merged.bin` is included in `releases/` (or generated in `.pio/build/waveshare_amoled_1_8/firmware_merged.bin`):
1. Open [Espressif ESPTool JS](https://espressif.github.io/esptool-js/) in Chrome or Edge.
2. Click **Connect** and select your ESP32-S3 USB-C port.
3. Set Flash Address to `0x0`, choose `firmware_merged.bin`, and click **Program**.
4. Press Reset (or unplug/replug USB-C).

---

## Setting the Clock (Onboard PCF85063 RTC)

The clock seeds itself with the build time on first boot and keeps time on the onboard `PCF85063` RTC. To sync exact time over USB-C Serial (`115200` baud), send:

```text
TIME 14:35:00
```

## Pinout Summary (Waveshare ESP32-S3-Touch-AMOLED-1.8)

| Peripheral | Interface / Pins |
| :--- | :--- |
| AMOLED (`SH8601` / `CO5300`) | QSPI: `CS=12`, `SCK=11`, `D0..D3=4,5,6,7`, `RST=TCA9554 P0`, `PWR=TCA9554 P1` |
| Touch (`FT3168` `0x38` / `CST820` `0x15`) | I2C `SDA=15`, `SCL=14`, `INT=21`, `RST=TCA9554 P2` |
| I/O Expander (`TCA9554`) | I2C `0x20` |
| 6-Axis IMU (`QMI8658`) | I2C `0x6B` |
| RTC (`PCF85063`) | I2C `0x51` |
| PMIC (`AXP2101`) | I2C `0x34` |
| Side Button (`BOOT`) | `GPIO 0` |
