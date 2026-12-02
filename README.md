<div align="center">
  <img src="media/redihat_logo.png" alt="REDIHAT LABS" width="180" />
  <h1>Slender DIV</h1>
  <p><strong>2.8" CYD (ESP32-2432S028) Firmware Edition — by REDIHAT LABS</strong></p>
  <p>Built on the classic ESP32 (v1) architecture from ESP32-DIV v1.7.2, tailored for 2.8" CYD hardware with external E07-433M20S PA/LNA switching, single-radio NRF24L01+PA+LNA, PN532 SPI NFC, GPS UART, IR transceiver, and the REDIHAT Red-on-Black theme.</p>
</div>

---

## Pre-Built Merged Binaries

Flash directly to **`0x0`** on an **ESP32-2432S028 (2.8" CYD)**:

| Target Board | File | Flash / Partitions | Key Highlights | SHA-256 |
| :--- | :--- | :--- | :--- | :--- |
| **16MB Upgraded CYD** | [`firmware/Slender-DIV-CYD-16MB-merged.bin`](firmware/Slender-DIV-CYD-16MB-merged.bin) | 16 MB (`default_16MB.csv`: 6.25 MB OTA app0/app1, 3.375 MB SPIFFS) | Classic ESP32 runtime + **BLE Rubber Ducky** (`NimBLEHIDDevice`) + bit-banged NVS touch calibration | `14F2B238CAC5B00038418FADB709375390E6724A4BE3E956EB34171C9B0E9F22` |
| **Standard 4MB CYD** | [`firmware/Slender-DIV-CYD-4MB-merged.bin`](firmware/Slender-DIV-CYD-4MB-merged.bin) | 4 MB (`huge_app.csv`: 3 MB app0 / No OTA, 896 KB SPIFFS) | Classic ESP32 runtime + **BLE Rubber Ducky** (`NimBLEHIDDevice`) + bit-banged NVS touch calibration | `6C4D79B021E61408A459E0A3203E3A8520A63770076BE9E764F5D6CC1E5C7946` |

> **Hardware Note:** The 16MB build targets classic ESP32 CYD boards upgraded to 16MB SPI flash while preserving **GPIO 16 (`NRF24 CE`)**, **GPIO 4 (`NRF24 CSN`)**, and **GPIO 17 (`PN532 SS`)** as normal GPIOs (PSRAM stays disabled so GPIO 16/17 remain conflict-free).

---

## Quick Flash (esptool)

**16MB Upgraded CYD:**
```bash
esptool --chip esp32 --baud 921600 write_flash -z --flash_mode dio --flash_freq 80m --flash_size 16MB 0x0 firmware/Slender-DIV-CYD-16MB-merged.bin
```

**Standard 4MB CYD:**
```bash
esptool --chip esp32 --baud 921600 write_flash -z --flash_mode dio --flash_freq 80m --flash_size 4MB 0x0 firmware/Slender-DIV-CYD-4MB-merged.bin
```

---

## 2.8" CYD + E07 PA Pinout (`BOARD_CYD`)

All radio, display, touch, storage, IR, NFC, and UART lines are mapped without GPIO conflicts:

| Subsystem | Bus / Interface | Pins |
| :--- | :--- | :--- |
| **ILI9341 Display (240x320)** | HSPI (`55 MHz`) | `SCLK=14`, `MOSI=13`, `MISO=12`, `CS=15`, `DC=2`, `RST=-1`, `BL=21` |
| **XPT2046 Touchscreen** | Dedicated Touch SPI | `CLK=25`, `MOSI=32`, `MISO=39`, `CS=33`, `IRQ=36` |
| **MicroSD Card** | VSPI | `SCK=18`, `MISO=19`, `MOSI=23`, `CS=5` |
| **CC1101 + E07-433M20S PA** | VSPI + PA/LNA | `SCK=18`, `MISO=19`, `MOSI=23`, `CS=27`, `GDO0(TX)=22`, `GDO2(RX)=35`, `TX_EN=4`, `RX_EN=0` |
| **NRF24L01+PA+LNA (Single Radio)** | VSPI | `SCK=18`, `MISO=19`, `MOSI=23`, `CE=16`, `CSN=4` (`radio2`/`radio3` disabled on CYD) |
| **PN532 NFC / RFID** | Software SPI on VSPI lines | `SCK=18`, `MISO=19`, `MOSI=23`, `SS=17` |
| **GPS (UART2, 9600 baud)** | UART2 | `RX=1`, `TX=3` |
| **Infrared (IR)** | Digital TX/RX | `RX=35`, `TX=22` |

---

## Firmware Highlights

- **Bit-Banged CYD Touch & 4-Corner NVS Calibration (`CYD28_TouchR`)**: Uses software bit-banged SPI (`CLK=25`, `MOSI=32`, `MISO=39`, `CS=33`, `IRQ=36`) to eliminate VSPI collisions with SD/CC1101/NRF24. Automatically launches 4-corner calibration (with automatic X/Y swap & axis inversion detection) on first boot when NVS `"sdiv_touch"` has no calibration saved, saves calibration persistently to ESP32 NVS, supports holding the touchscreen during startup splash to force recalibration, and adds **Touch -> Calibrate** inside **Settings** as well as **Tools -> Touch Calibrate**.
- **REDIHAT Branding & Theme**: Custom REDIHAT LABS boot splash (`184x136` RGB565), `"Slender DIV"` UI & serial banner, `0xF800` crimson-red accents on pure black dark theme surfaces, and 100% backlight brightness on startup.
- **Clean E07 PA/LNA Control**: Built directly into `subghz.cpp` (`subghzSetPa`), switching `TX_EN=4` and `RX_EN=0` strictly mutually exclusively across Replay, Saved Profiles, Jammer, Brute Force, and Jamming Detector, and returning both pins to idle on exit.
- **Single-NRF24 CYD Isolation**: Guards secondary/tertiary `RF24` instances (`BleJammer`, `ProtoKill`) and routes Scanner, ESB Sniffer, ESB Replay, and MouseJack exclusively through `CE=16` / `CSN=26`, keeping Touch `CLK=25`, CC1101 `CS=27`/`GDO0=22`, and PA `TX_EN=4` untouched.
- **Reliable SD Card Remounting**: Defers SD mount cleanly past boot for classic ESP32 stability and enables mounting automatically as soon as any SD-backed feature opens.

---

## Features Included

- **Wi-Fi**: Packet Monitor (+ SD PCAP capture), Beacon Spammer, Deauther, Wi-Fi Scanner, Captive Portal (+ AP Cloner), Probe/Karma Attack, Channel Analyzer, Web Firmware Update.
- **Bluetooth / BLE**: BLE Spam, BLE Scanner, BLE Jammer, BLE Sniffer, BLE Rubber Ducky (enabled in both 16MB and 4MB builds).
- **2.4 GHz (NRF24)**: 2.4 GHz Channel Scanner, Protocol Kill / Jammer, ESB Sniffer & Replay, MouseJack & Keystroke Injector.
- **Sub-GHz (CC1101)**: Replay Attack, Saved Profiles, Sub-GHz Jammer, De Bruijn / Brute Force, Jamming Detector.
- **Infrared (IR)**: Capture & Replay, Saved Profiles, Universal IR Controller.
- **RFID / NFC (PN532)**: Card Reader, Clone, Sector Dump, Access Decode, Erase, Disrupt/Jam Reader.
- **GPS & System Tools**: Wardriver (WiGLE CSV), Satellite Scanner, SD File Manager, SD Firmware Updater, Touch Calibrate, Display/Accent/Scan Settings.

---

## Building From Source

### PlatformIO (Recommended)
```bash
# Build 16MB upgraded CYD firmware + merged binary
pio run -e Slender-DIV-CYD-16MB

# Build standard 4MB CYD firmware + merged binary
pio run -e Slender-DIV-CYD-4MB
```
Merged `.bin` files are automatically generated in `firmware/`.

> **Windows Note:** If repository path depth exceeds Windows 260-character path limits during library compilation, map a short drive letter (e.g., `subst W: <repo-path>`) before running `pio run -d W:\`.

### Arduino IDE
1. Open `ESP32-DIV/ESP32-DIV.ino` (`BOARD_CYD` is pre-selected in `ESP32-DIV/BoardConfig.h`).
2. Select **ESP32 Dev Module** (`esp32` board package v2.0.x), Flash Size **16MB (128Mb)** (`default_16MB`) or **4MB (32Mb)** (`huge_app`, 3MB APP / No OTA).
3. Apply `Libraries/User_Setup cyd.h` to your `TFT_eSPI` setup and install libraries listed in `platformio.ini`.

---

## Credits & License

- Original `ESP32-DIV` firmware by [CiferTech](https://github.com/cifertech/ESP32-DIV)
- **Slender DIV** 2.8" CYD edition maintained by **REDIHAT LABS** ([`github.com/REDIHAT/slender-div`](https://github.com/REDIHAT/slender-div))
- Distributed under the **MIT License** — see [`LICENSE`](LICENSE).
