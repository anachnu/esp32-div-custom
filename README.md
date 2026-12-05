<p align="center">
  <img src="sentinel-logo.png" width="240" alt="Sentinel">
</p>

<h1 align="center">🏴‍☠️ SENTINEL</h1>

<p align="center">Credits to Cifertech https://github.com/cifertech/ESP32-DIV Custom firmware for the <strong>ESP32-DIV V2</strong> handheld
multi-band wireless toolkit (ESP32-S3 + 2.8" TFT + 3× NRF24L01 + CC1101 shield),
built on the upstream <a href="https://github.com/cifertech/ESP32-DIV">ESP32-DIV</a>
<b>v1.7.2</b> (MIT). Boot logo: the black galleon — jolly roger.</p>

*Original documentation: [README-UPSTREAM.md](README-UPSTREAM.md)*

## The device

5 antenna ports (3× NRF24L01 + CC1101 shield), 2.8" touch TFT, PCF8574 side
buttons, IP5306 PMIC on a 103450 3.7 V 2000 mAh Li-Po pack, dual USB-C.

| | |
|---|---|
| ![Front](docs/hardware/front.jpg) | ![Back](docs/hardware/back.jpg) |
| ![Side 1](docs/hardware/side-1.jpg) | ![Battery pack](docs/hardware/battery.jpg) |
| ![Side 2](docs/hardware/side-2.jpg) | |

## Screenshots

| | |
|---|---|
| ![Boot PIN keypad](docs/pin-entry.jpg) | ![Main menu](docs/main-menu.jpg) |
| ![WiFi menu](docs/wifi-menu.jpg) | ![Bluetooth menu](docs/bluetooth-menu.jpg) |
| ![SubGHz menu](docs/subghz-menu.jpg) | ![2.4GHz menu](docs/rf24-menu.jpg) |
| ![More menu](docs/more-menu.jpg) | ![Tools menu with Change PIN](docs/tools-menu.jpg) |


## Features added on top of v1.7.2

| Feature | Menu path | What it does |
|---------|-----------|--------------|
| **AirTag Radar** | Bluetooth → p2 | Marauder-style proximity radar for Apple FindMy advertisements. Rolling-raster sweep, three RSSI range rings (−55/−72/−88 dBm), orange selection ring per tag, distance estimate `d ≈ 10^((−59 − rssi)/20)` m. |
| **SubGHz Spectrum** | Sub-GHz | CC1101 roll-raster waterfall across the three CC1101 bands (300–348 / 387–464 / 779–928 MHz), thermal colormap, auto peak readout `PK <dbm> <MHz>`. Hardware **LEFT/RIGHT switches bands**. |
| **RF Scope (OOK)** | Sub-GHz | Live RSSI envelope oscilloscope with dBm gridlines, auto noise-floor, burst counter and modulation fingerprint (OOK / FSK? / NOISE). **Freq−/Freq+** cycles RF presets. |
| **NRF24 Multi** | Sub-GHz | Three NRF24L01 modules scanning the 2.4 GHz band **in parallel** by carrier-detect (RPD register), one third of the band per module. Per-module RX/TX-only probe at startup. |
| **Bug Hunter** | Sub-GHz | RF carrier locator for continuous emitters (classic 315/433/868 MHz "spy bugs"): RSSI **seismograph strip**, radar rings with blip by carrier strength, **trend arrows** (▲ approaching / ▼ leaving), on-target timer, and an **Auto** mode that cycles all RF presets until a carrier locks. Controls: **Freq−/Freq+** presets, **Reset** re-baselines the noise floor. |
| **Battery gauge fix** | status bar | Stock v1.7.2 reads `BATTERY_ADC_PIN -1` on V2 → indicator is hard-wired to 0%. This build reads GPIO2 (100k/100k divider from VBAT, per the v2 Main Schematic). |
| **Sentinel boot identity** | boot | Galleon splash (bitmap, staged ink-in, gold keyhole glint) + `SENTINEL / the silent fleet` title. The cifertech skull loading loop is gone from boot. |
| **Boot PIN lock** | every boot | 5-digit PIN, configured on first run, stored as an FNV-1a hash in `/config/settings.json`. 3 wrong tries → 30 s lockout. Input: hardware buttons (cursor + SELECT); touch supported. |
| **Change PIN** | Tools → Change PIN | Verify the current PIN, then create + confirm a new one; 30 s lockout after 3 false verifications. |

**Menu locations (v1.7.2-style UI):**

```
Bluetooth      → page 2 → "AirTag Radar"
Sub-GHz        → "SubGHz Spectrum" / "RF Scope (OOK)" / "NRF24 Multi" / "Bug Hunter"
```

**Fixes included (vs upstream v1.7.2):**

* **CC1101 reconfiguration freeze** — every ELECHOUSE SPI operation starts with an
  unguarded `while(digitalRead(MISO));`. Re-tuning the radio while it is in RX
  leaves GDO1 high and the wait loop spins forever → the whole UI freezes.
  This build wraps all driver waits with a ~1 ms escape + 1/s console log
  (`[CC1101] MISO HIGH wait timeout`) and always does
  `setSidle() → setMHZ() → SetRx()` on frequency changes (the pattern the
  upstream Jamming Detector uses). The feature can no longer hang by design.

**Known upstream bug (unfixed here):** the stock "Skimmer Detect" item reboots
this hardware — it was not part of this fork's changes and has been left alone.

## Build

Toolchain that reproduces this build (Arduino-ESP32 **core 2.x**, not 3.x — the
upstream source targets the 2.x LEDC/NimBLE-APIs):

```bash
arduino-cli core install esp32:esp32@2.0.17
arduino-cli lib install NimBLE-Arduino@1.4.3 arduinoFFT@1.6.2 \
  XPT2046_Touchscreen PCF8574 RC-Switch RF24 "Adafruit PN532"
# TFT_eSPI: copy `Libraries/User_Setup v2.h` over `TFT_eSPI/User_Setup.h`
# SmartRC-CC1101: `ELECHOUSE_CC1101_SRC_JT_DRV.cpp` renamed *.bak (duplicate symbols)

arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB" ESP32-DIV
```

### Source changes vs upstream (needed on any fresh core)

* `config.h` — `#include <FS.h>` + `using fs::FS;` **before** `<WebServer.h>`
  (TFT_eSPI's smooth-font path defines `FS_NO_GLOBALS`, hiding the global alias).
* `config.h` — namespace declarations for the three new Sub-GHz tools.
* `wifi.cpp` — `ieee80211_raw_frame_sanity_check` marked `__attribute__((weak))`.
* `shared.h` — `BATTERY_ADC_PIN = 2` for `BOARD_ESP32_DIV_V2`.
* `bluetooth.cpp` — `namespace AirTagRadar` appended (same NimBLE scan filter as
  the upstream AirTag Sniffer: Apple mfr `0x004C` type `0x12`, or continuity
  `0x07` prefix `0x05`).
* `subghz.cpp` — `namespace SubGHzSpectrum`, `namespace RfScope`,
  `namespace Nrf24Multi` appended. Each subghz namespace owns its own private
  `runUI()`/frequency list — reference them as `replayat::runUI()`,
  `replayat::freqCount()`, `replayat::subghz_frequency_list`.
* Menu items live in `ESP32-DIV.ino` (`bluetooth_page1_items` with its parallel
  icons array and **both** dispatch sites, `subghz_submenu_items` with both
  dispatch sites, item-count constants updated accordingly).

## Flash (already-built binary)

`bin/ESP32-DIV.ino.bin` — app image only. The stock bootloader/partitions/NVS
are untouched; flash the application at its partition offset:

```bash
esptool --chip esp32s3 --port <PORT> --baud 460800 write_flash 0x10000 bin/ESP32-DIV.ino.bin
```

Or update over-the-air from the device itself: copy `bin/ESP32-DIV.ino.bin` to
the SD card as `firmware.bin` → **Tools → Update Firmware**.

## Hardware

Same as stock ESP32-DIV v2 — no wiring changes required. Radio shield pin map
(from `Schematic/v2/Shield-Schematic.jpg`):

| Radio | CE | CSN | SCK | MOSI | MISO | Other |
|-------|----|-----|-----|------|------|-------|
| NRF24 #1 | 15 | 4 | 12 | 11 | 13 | — |
| NRF24 #2 | 47 | 48 | 12 | 11 | 13 | — |
| NRF24 #3 | 14 | 21 | 12 | 11 | 13 | — |
| CC1101 | — | 5 | 12 | 11 | 13 | GDO0=6, GDO2=3 |
| Battery sense | — | — | — | — | — | GPIO2 (÷2 divider) |

## License

MIT (upstream Anachnu) — see [LICENSE](LICENSE).
