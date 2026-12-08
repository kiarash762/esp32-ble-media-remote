# ESP32 BLE Media Remote

Turn any standard ESP32 board into a wireless Bluetooth Low Energy (BLE) HID keyboard and media controller—no extra components required. Uses the built-in **BOOT** button (`GPIO 0`) and onboard LED (`GPIO 2`).

## Features
- **Zero external hardware needed:** Works out of the box using the ESP32's onboard `BOOT` button.
- **Dual HID Report Map:** Supports both Consumer Control (Media Keys) and standard Keyboard shortcuts (`Win+L` lock screen).
- **Multi-click & Long-press detection:**
  - **1x Click:** Play / Pause
  - **2x Click:** Next Track
  - **3x Click:** Previous Track
  - **Long Press (~0.8s):** Mute / Unmute
- **Serial Control Interface (115200 baud):** Trigger BLE actions from a connected PC (`play`, `next`, `prev`, `mute`, `volup`, `voldown`, `lock`, `status`).
- **Status LED (`GPIO 2`):** Blinks slowly while advertising; flashes on button actions once paired.

## Hardware
- Any ESP32 development board (tested on `ESP32-D0WD-V3` / ESP32 Dev Module)
- Built-in `BOOT` button on `GPIO 0`
- Built-in LED on `GPIO 2`

## Build & Upload (Arduino IDE / `arduino-cli`)
No third-party libraries required—uses the built-in ESP32 Arduino Core BLE HID stack.

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 .
arduino-cli upload -p COM6 --fqbn esp32:esp32:esp32 .
```

## Pairing
1. Power the ESP32 via USB or battery.
2. Open Bluetooth settings on Windows or Android/iOS and pair with **`ESP32-Remote`**.
3. Use the `BOOT` button to control media playback wirelessly.
