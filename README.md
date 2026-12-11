# RP2350 SPI-to-HDMI Converter

This project converts a Raspberry Pi Pico 2 (RP2350) into a transparent digital-to-digital bridge. It captures high-speed SPI video signals (ILI9341/ST7789 LCD protocol) and I2S digital audio from a host controller (such as an ESP32-S3 running Retro-Go) and outputs a standard 640x480p HDMI signal with fully integrated digital audio. **Note:** This has been specifically designed around a Retro-Go system and how it outputs SPI signals & I2S audio and has not been tested on any other device or system, however, in theory, it will work on other systems as long as the SPI output matches.

---

## Features
* **High-Speed SPI Video Capture:** Efficiently processes 16-bit RGB565 pixel streams at up to 40 MHz SPI clock speeds using RP2350 PIO and DMA.
* **Scanline-Doubled Video Output:** Upscales a 320x240 LCD output to standard 640x480p (60Hz, VIC 1) using scanline doubling.
* **Aspect Ratio Modes:** Support for dynamic 4:3 Pillarbox and 16:9 Stretch modes, toggleable via a hardware button (**short press**).
* **HDMI/DVI Output Toggle:** **Long-press** (≥1.2 s) the same button switches between HDMI (with audio data islands) and pure DVI (silent) output. The choice is persisted in flash and restored at boot, so one firmware works on HDMI sinks (TVs) and DVI-input sinks (which reject HDMI data islands). Standard boot without a saved record is HDMI+audio.
* **NO SIGNAL Overlay:** After 30 s without SPI data, a red "NO SIGNAL" banner is composited over the retained last frame (the framebuffer is *not* wiped), so a paused/static host keeps its picture behind the warning and recovery is instant.
* **Lookup Table (LUT) Brightness/Gamma Correction:** Enhances readability in dark games (e.g., Doom) using approximately 4.1 KiB of channel-separated lookup tables for gamma correction and shadow boosting without highlight clipping. The full 128 KiB pixel LUT is compiled only when non-default color saturation is requested.
* **Standard I2S Stereo Audio Capture:** Implements robust edge-triggered Standard I2S capture on a second PIO state machine.
* **Linear Interpolation Sample Rate Converter (SRC):** Tracks the incoming I2S rate and converts it to the 48kHz HDMI audio standard.
* **Profile-Selected DSP Filtering:**
  * **DC Blocker:** Centers the waveform to eliminate offset clicks and pops.
  * **4-Stage Low-Pass Filter (LPF):** Automatically adjusts cutoff frequencies based on measured physical rate and display aspect ratio (e.g., ~1200Hz LPF for Doom to remove upsampling hiss, ~2000Hz LPF for Gameboy to smooth square waves, and pure bypass for Atari Lynx).

---

## How It Works

```mermaid
graph TD
    subgraph Host ["Host (e.g. ESP32-S3)"]
        A[Retro-Go] -->|40 MHz SPI Video| B(SPI Master)
        A -->|Standard I2S Audio| C(I2S Master)
    end

    subgraph RetroBridge ["Retro-Bridge (RP2350)"]
        B -->|40 MHz MOSI/DC| D[PIO0 & DMA Ring Buffer]
        C -->|32fs BCK/WS/DAT| E[PIO1 Capture SM]
        K[Button GPIO22] -->|short=aspect, long=HDMI/DVI| G

        D -->|Frame Buffer Write| F[Core 0 Loop + flash save]
        E -->|Stereo Frame Push| G[Core 1 audio_task + button]

        G -->|"1. I2S Alignment + Profile Gain"| H[DSP Pipeline]
        H -->|2. DC Blocker| H
        H -->|3. LERP SRC to 48kHz| H
        H -->|4. Adaptive 4-Stage LPF| H

        G -->|toggle request| F
        F -->|persist mode record| L[Flash last sector]

        F -->|Scanline Callback + NO SIGNAL overlay| I[Core 1 HSTX Out]
        H -->|HDMI Data Island, HDMI mode only| I
    end

    I -->|TMDS Pairs| J[HDMI Monitor / TV]
```

### Video Pipeline
Core 0 runs the SPI state machine parser. Pixel bytes are transferred through a 16KB DMA ring buffer to absorb high-speed bursts while the parser updates the framebuffer. It decodes standard display commands (0x2A for column address, 0x2B for row address, and 0x2C for RAM write) and populates a 320x240 RGB565 framebuffer. Core 1 generates the output, doubling scanlines and adding pillarboxes if in 4:3 mode. The scanline callback also composites the red "NO SIGNAL" overlay over the retained last frame after 30 s without SPI data. HDMI↔DVI protocol switching (button long-press) takes effect live by switching command lists; the persisted setting is written to flash by Core 0 with video output briefly paused and resynced around the write.

### Audio Pipeline
Core 1 runs the `audio_task` in its background loop (between DMA scanline interrupts); it also handles the aspect/protocol button (short press = aspect, long press = protocol toggle, persisted via Core 0). The RP2350 acts as an I2S slave, synchronizing to the host's word select (WS) and bit clock (BCK). The captured samples are aligned and given profile-specific input gain, processed through a DC blocker, converted to 48kHz via a linear phase accumulator, filtered according to the selected profile, and then packed into HDMI Data Island packets (HDMI mode only; in DVI mode no islands are sent and the queue is reset on toggle).

---

## Hardware Wiring Guide

### Board backend

There is exactly one supported backend: the RP2350 **HSTX** peripheral (`pico_hdmi`) driving TMDS on **GPIO12-19**. HSTX is only available on those pins, so use a board/breakout that exposes them to an HDMI/DVI connector or TMDS breakout (e.g. Pico 2 / RP2350-Tiny based boards). Output *mode* variants are selected with the `SPI_TO_HDMI_*` CMake options documented under [Custom Configurations](#2-custom-configurations) — there is no board-profile variable.

| Signal Name | Pico 2 GPIO | Wire Color / PCB Label | Description |
| :--- | :---: | :---: | :--- |
| **SPI MOSI** | **0** | MOSI / SDA | ILI9341/ST7789 Serial Data Line |
| **SPI D/C** | **1** | D/C / RS | Data / Command Selection |
| **SPI CLK** | **2** | SCLK / SCK | SPI Serial Clock |
| **SPI CS** | **3** | CS | Display Chip Select |
| **I2S DATA** | **4** | I2S_DIN / DAT | Digital Audio Serial Data |
| **I2S BCK** | **5** | I2S_BCK / CLK | Digital Audio Bit Clock |
| **I2S WS** | **6** | I2S_LRC / WS | Digital Audio Word Select |
| **HDMI TXC-** | **12** | TXC- | HDMI Clock Pair (Negative) |
| **HDMI TXC+** | **13** | TXC+ | HDMI Clock Pair (Positive) |
| **HDMI TX0-** | **14** | TX0- | Blue/Sync Channel (Negative) |
| **HDMI TX0+** | **15** | TX0+ | Blue/Sync Channel (Positive) |
| **HDMI TX1-** | **16** | TX1- | Green Channel (Negative) |
| **HDMI TX1+** | **17** | TX1+ | Green Channel (Positive) |
| **HDMI TX2-** | **18** | TX2- | Red Channel (Negative) |
| **HDMI TX2+** | **19** | TX2+ | Red Channel (Positive) |
| **ASPECT BTN**| **22** | BTN | Grounding button: short press toggles 4:3/16:9 aspect, long press (≥1.2 s) toggles HDMI/DVI output protocol (persisted) |
| **UART TX** | **28** | UART TX | Diagnostics stdio output (only with `SPI_TO_HDMI_DIAGNOSTICS=ON`) |
| **UART RX** | **29** | UART RX | Diagnostics stdio input (only with `SPI_TO_HDMI_DIAGNOSTICS=ON`) |

Build the default HSTX UF2:

```bash
cmake -S . -B build-default -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico2 -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build-default
```

The output is `build-default/spi_to_hdmi.uf2`. A prebuilt UF2 is also available at `firmware/spi_to_hdmi_default_hstx.uf2`.

---

## HDMI Compatibility Notes

- **Default HSTX**: uses RP2350 HSTX on GPIO12-19. Recent compatibility improvements include libdvi-aligned AVI InfoFrame fields and periodic AVI repetition during blanking.
- **DVI-input sinks (important)**: HDMI data islands are *incompatible* with DVI inputs. A DVI receiver extracts sync from lane-0 TMDS control symbols; during data islands lane 0 carries TERC4-encoded header bits instead, so the sink detects a signal (blue LED) but never displays a picture. This was confirmed on an EIZO monitor fed via an HDMI→DVI adapter: every build containing data islands failed there regardless of island placement (hsync vs back porch) or contents, while pure-DVI builds (and the Waveshare `01-DVI` libdvi demo, which sends plain DVI with no EDID interaction) worked. HDMI-input sinks (TVs, Dell) accept both HDMI-with-islands and plain DVI video.
- **Shipping behaviour**: standard boot is HDMI+audio. **Long-press the aspect button** to switch to pure DVI (silent) for DVI-input sinks; the choice is persisted in flash (last sector) and restored at boot. Switching protocols live pauses video output briefly (~0.1–0.3 s black/relock) while the setting is written. The Waveshare demo's "works everywhere" behaviour is exactly this always-DVI mode, at the cost of HDMI audio.
- For 640x480@60 in HDMI mode, data islands sit in the hsync pulse because the 48px back porch cannot fit preamble+island+video preamble/guard (54px); a `640x480-bpdi` timing variant (front 8 / back 56) exists via CMake but was not needed once the DVI-input root cause above was identified.

## Hardware Compatibility & Acoustic Noise Note

Due to high-speed differential TMDS signal generation (252 MHz HSTX pin switching on GPIO 12–19), some third-party RP2350 development boards may exhibit physical **acoustic coil whine / capacitor hum**. This is a mechanical hardware characteristic caused by lower-grade decoupling capacitors (piezoelectric effect) under rapid $dI/dt$ power rail switching.

### Tested Board Results:
* **Original Raspberry Pi Pico 2**: **Quiet / No Issue**
* **WeActStudio RP2350 (V10)**: **Quiet / No Issue**
* **WeActStudio RP2350 (V20)**: **Quiet / No Issue**
* **Waveshare RP2350-Plus**: **Quiet / No Issue**
* **Waveshare RP2350-Tiny**: **Quiet / No Issue** (used in Martendo32)
* **Generic Red RP2350 (AliExpress)**: **Exhibits Coil Whine** (Physical capacitor vibration under HSTX pin switching)

If you experience acoustic whine, it is purely mechanical component vibration on that specific board design and does not affect functionality or longevity. For a silent hardware setup, we recommend using an **Original Raspberry Pi Pico 2** or one of the above boards.

> **Hardware Mitigation Tip:** If using a board with acoustic whine, applying a small dab of non-conductive **hot glue** directly over the crystal oscillator package and its surrounding load capacitors acts as a mechanical potting/damping compound, significantly muffling or silencing the acoustic vibrations.

### Onboard RGB LED Feedback

The Waveshare RP2350-Tiny includes an onboard **WS2812B** RGB LED indicator (GPIO16). The firmware does **not** flash it at boot by default (no ≈3 s startup delay, GPIO16 unused for LED purposes). Build with `-DSPI_TO_HDMI_STARTUP_LED=ON` to restore the three-flash (≈1 Hz, before video starts) boot indication.

> **Known quirk — LED may glow randomly during operation:** on this board GPIO16 is shared between the WS2812B data input and HSTX D1− (green TMDS lane). After the boot flash, HSTX owns the pin, so the LED sits on the 252 Mbps TMDS waveform and may latch random colours (sometimes white). This is harmless and not a fault indicator. Do **not** "fix" it by keeping the pin for the LED after boot — holding D1− low visibly destroys the picture (tested).
>
> **Recommendation: remove the onboard LED from the board.** The correct fix is hardware: desolder/remove the WS2812B LED on the RP2350-Tiny module (or otherwise disconnect its DIN from GPIO16). The LED is only an input tap on the GPIO16 net — removing it does not affect the HSTX D1− signal to the HDMI connector or the picture. No firmware setting can both keep the TMDS lane intact and guarantee the LED stays dark, because both share the same wire.

<img width="857" height="528" alt="image" src="https://github.com/user-attachments/assets/2358cc54-48c7-4929-8ac7-530920e1b0aa" />


---

## Developer Integration Guide

### 1. Adapting to Non-Retro-Go Projects
You can connect this bridge to any microcontroller (e.g., STM32, ESP32, Arduino) that outputs SPI display signals and/or I2S audio.

#### Expected SPI Display Protocol:
The PIO decoder expects an emulation of the **ILI9341/ST7789** controller. The host must send commands by driving the D/C (Data/Command) line Low, and data by driving it High.
* **Column Address Set (0x2A):** Followed by 4 bytes (Start Column MSB/LSB, End Column MSB/LSB).
* **Row Address Set (0x2B):** Followed by 4 bytes (Start Row MSB/LSB, End Row MSB/LSB).
* **RAM Write (0x2C):** Followed by a stream of 16-bit RGB565 pixels (2 bytes per pixel, MSB first).

If your host project uses a different display driver, it may work out-of-the-box as long as it uses the same standard address commands (0x2A, 0x2B, 0x2C).

#### Expected I2S Audio Protocol:
The audio capture module expects **Standard I2S** (MSB-first, 16-bit stereo, 32fs frame structure). 
* **WS Polarity:** WS Low is the Left channel, WS High is the Right channel.
* **Clock delay:** There must be a 1-clock cycle delay between the WS transition and the start of the MSB.
* **Sign representation:** Data should be standard 16-bit signed integers (two's complement).
* **Clock rates:** The bridge automatically tracks and converts input sample rates between **8 kHz** and **192 kHz**. The supplied audio profiles have been hardware-tested with Retro-Go's approximately 22 kHz and 32 kHz outputs.

### 2. Custom Configurations
Several macros at the top of src/main.c allow you to configure behavior:

* **`ASPECTBUTTON`:** Change this to redirect the aspect ratio button pin (GPIO22 default). Short press (<1.2 s, acted on release) toggles 4:3/16:9 aspect; long press (≥1.2 s) toggles HDMI/DVI output protocol and persists it to flash. Aspect is session-only unless a protocol save happens afterwards (it is captured into the record then); protocol choice persists across power cycles.
* **Core Voltage Regulation:** You can adjust the internal core voltage regulator setting to reduce power consumption or acoustic coil whine on certain third-party RP2350 boards:
  ```c
  #define VREG_VOLTAGE_LEVEL VREG_VOLTAGE_1_20 // Default: 1.20V 
  ```
  Options include `VREG_VOLTAGE_1_10` (1.10V), `VREG_VOLTAGE_1_15` (1.15V), or `VREG_VOLTAGE_1_20` (1.20V).
* **Audio Volume Gain:** You can adjust the post-profile output scaling percentage:
  ```c
  #define AUDIO_VOLUME_PERCENT         100     // 100 = 100% (default), 120 = 120% (+20% boost)
  ```
  Values above 100 boost the volume (e.g. `120` for +20% boost, `150` for +50% boost). Built-in overflow clamping prevents digital clipping distortion. Profile-specific unity or 2x input gain is selected separately. When set to `100`, this additional volume calculation compiles out completely for zero overhead.
* **Image Correction:** You can adjust overall image brightness, shadow boost, and color saturation (vibrancy):
  ```c
  #define ENABLE_BRIGHTNESS_CORRECTION 1
  #define BRIGHTNESS_GAMMA             0.9f   // Lower = more detail in dark areas
  #define BRIGHTNESS_GAIN              1.0f    // Scales overall brightness
  #define BRIGHTNESS_OFFSET            2       // Flat offset added to black levels
  #define COLOR_SATURATION             256     // 256 = default, < 256 = muted, > 256 = boosted
  ```
  
  **Color Saturation Control:**
  The `COLOR_SATURATION` option allows you to scale the vibrancy of the colors. 
  - `256` represents 100% default saturation.
  - Setting this to a lower value (e.g., `204` for 80% saturation) will mute/soften the colors to prevent them from looking overly rich on highly saturated screens like TVs.
  - Setting this to a higher value (e.g., `300`) will boost the colors.
  - When set to `256` (the default), the entire saturation algorithm compiles out completely to guarantee **absolute zero performance overhead** in the hot pixel loop.

* **Audio Profiles:** Profile selection is defined and documented in `src/audio_profiles.c`, with the public types in `include/audio_profiles.h`. Rules are applied in this order so that a specific video override can inherit a broad sample-rate filter:

  | Profile/rule | Match | Input gain | Low-pass filter |
  | :--- | :--- | :---: | :---: |
  | Default | 36 kHz and above, or no lower-rate match | 2x | Bypass |
  | Low-rate / Doom | Below 24 kHz | 2x | ~1200 Hz |
  | Game Boy | 24–36 kHz with a narrow active window | 2x | ~2000 Hz |
  | Lynx | 24–36 kHz with height 102/204 or aspect ratio at least 1.3:1 | 2x | Bypass |
  | Celeste override | 320x182 active window | Unity | Inherits the rate-selected filter |

  To support a source that needs different treatment, add a readable rate/aspect rule or a later video-specific override in `audio_profile_select()`. Keep the default unchanged so sources without a special requirement retain the established behaviour. Address windows can represent partial updates as well as full frames, so test menu transitions and gameplay before relying on a new dimension rule.

* **Build-time video options (CMake cache variables):** These are validated at configure time (invalid values are a fatal error) and printed in the configure log as `SPI_TO_HDMI config: ...`. Defaults reproduce the shipping firmware:
  | Option | Values (default) | Effect |
  | :--- | :--- | :--- |
  | `SPI_TO_HDMI_VIDEO_MODE` | `640x480` (default), `640x480-bpdi`, `1280x720` | Output timing: CEA 640x480@60 VIC 1; same with data islands moved to an enlarged back porch (front 8/back 56); CEA 1280x720@60 VIC 4 (372 MHz sysclk, positive sync, diagnostic scaling) |
  | `SPI_TO_HDMI_DVI_MODE` | `OFF` (default), `ON` | Compile-time boot protocol: `OFF` = HDMI+audio standard, `ON` = pure DVI silent. A persisted button choice (flash record) overrides this at boot when present |
  | `SPI_TO_HDMI_STARTUP_LED` | `OFF` (default), `ON` | WS2812B boot flash before video starts (≈3 s delay when ON; OFF = no flash, faster boot) |
  | `SPI_TO_HDMI_PAD_DRIVE` | `4MA` (default), `2MA`, `8MA`, `12MA` | HSTX GPIO drive strength |
  | `SPI_TO_HDMI_PAD_SLEW` | `SLOW` (default), `FAST` | HSTX GPIO slew rate |
  | `SPI_TO_HDMI_SUPPRESS_AVI` | `OFF` (default), `ON` | Diagnostic: never send periodic AVI InfoFrame |
  | `SPI_TO_HDMI_DIAG_*` | `OFF` (default) | Mutually exclusive diagnostics (at most one ON; each forces DVI-mode line handling except noted): `DIAG_PREAMBLE_ONLY` (DVI + video preamble/guard), `DIAG_VBLANK_NULL_DI` (null island on blanking lines), `DIAG_ACTIVE_NULL_DI` (null island on active lines), `DIAG_VBLANK_REAL_DI` (real audio islands on blanking lines) |
  | `SPI_TO_HDMI_DIAGNOSTICS` | `OFF` (default), `ON` | Enables the diagnostics logging below (`ENABLE_DIAGNOSTICS`) |

* **Diagnostics Logging:** Event-driven diagnostics can report video acquisition/loss, stable address-window changes, audio activity, selected audio profiles, PIO stalls, invalid windows, HDMI queue throttling, and a compact health summary every 10 seconds. Transient window activity is counted in the health line without flooding the serial output. Enable diagnostics when configuring the build:
  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPI_TO_HDMI_DIAGNOSTICS=ON
  ```
  Compile, flash, and connect a serial monitor to the UART stdio pins (GPIO28 TX / GPIO29 RX, 115200 baud; USB CDC stdio is disabled in this project). Diagnostic writes are deferred until an SPI-idle gap to protect real-time video capture. If a source provides no safe gap, messages may be delayed or omitted rather than interrupting video. Set the option to `OFF` for normal builds; diagnostics are then compiled out (default binary is byte-identical either way when OFF).

  The compact `HEALTH` fields are:

  | Field | Meaning |
  | :--- | :--- |
  | `spi`, `payload` | Estimated active SPI clock and average payload throughput |
  | `writes` | RAM-write (`0x2C`) commands per second; this is not necessarily display refresh rate |
  | `windows` | Row-address windows observed during the reporting interval, including partial updates |
  | `backlog` | Maximum pending entries observed in the 4,096-entry SPI DMA ring |
  | `audio`, `rate`, `queue` | I2S stream activity, tracked input rate, and current HDMI audio queue level |
  | `throttles` | HDMI audio samples intentionally dropped while the queue was full |
  | `vstall`, `astall`, `badwin` | Cumulative video/audio PIO stall observations and invalid address windows |

  `AUDIO active` means I2S frames are arriving; the samples may still contain digital silence. Stable abnormal audio rates and SPI clocks above 45 MHz generate separate `WARN` lines.

### 3. Compilation
To build the project, use the standard Raspberry Pi Pico CMake workflow:
```bash
# Configure the build directory (defaults: 640x480 HDMI+audio boot, SLOW/4MA pads, LED flash off)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico2 -DPICO_SDK_PATH=/path/to/pico-sdk

# Build the binary
cmake --build build --config Release
```
This produces `build/spi_to_hdmi.uf2` which can be flashed onto your Pico 2. A prebuilt copy of the default configuration is at `firmware/spi_to_hdmi_default_hstx.uf2`.

CMake cache options (`SPI_TO_HDMI_VIDEO_MODE`, `SPI_TO_HDMI_DVI_MODE`, `SPI_TO_HDMI_PAD_DRIVE`, `SPI_TO_HDMI_PAD_SLEW`, diagnostics, ...) are documented under [Custom Configurations](#2-custom-configurations) above; check the `SPI_TO_HDMI config:` line in the configure log to confirm what was actually built. Example — always-DVI boot (Waveshare-demo behaviour, silent):

```bash
cmake -S . -B build-dvi -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico2 -DPICO_SDK_PATH=/path/to/pico-sdk -DSPI_TO_HDMI_DVI_MODE=ON
cmake --build build-dvi
```

Build the firmware as described above.

---

## Acknowledgements
* This project is heavily built upon and relies on the excellent [pico_hdmi](https://github.com/fliperama86/pico_hdmi) library by [fliperama86](https://github.com/fliperama86), which provides the core video generation, HSTX configurations, and TMDS encoding engine for the Raspberry Pi Pico 2. This project would not have been possible without it.
* Original implementation and code base inspiration: [SPI2HDMI](https://github.com/DynaMight1124/SPI2HDMI) by **DynaMight1124** — thanks for the code this project is based on.

---

## License
This project is open-source and available under the MIT License.
