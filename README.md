# ESP32-C3 Mini Keychain Companion & Games

A compact single-button keychain firmware for **ESP32-C3 SuperMini** with a **0.96" I2C OLED (128x64)** display and a **TTP223 capacitive touch button**, powered by a **3.7V LiPo/Li-ion battery**.

## Hardware Wiring

- **OLED 0.96" (I2C)**
  - `VCC` -> `3.3V`
  - `GND` -> `GND` (`G`)
  - `SDA` -> `GPIO 8`
  - `SCL` -> `GPIO 9`
- **TTP223 Touch Module**
  - `VCC` -> `3.3V`
  - `GND` -> `GND` (`G`)
  - `I/O (SIG)` -> `GPIO 10`
- **Power (3.7V Battery)**
  - Battery `+` (via TP4056 charger & power switch) -> `5V`
  - Battery `-` -> `GND` (`G`)

## Controls (Single Touch Button on GPIO 10)

- **Tap:** Trigger mode action (cycle Buddy expressions, jump/flap/switch lanes/catch/roll/flip/react).
- **Long Press (~750 ms):** Cycle through all modes.
- **Auto Screen Sleep:** Automatically turns off the OLED display after 45 seconds of inactivity in idle-safe modes to save battery; tap to wake.

## Included Modes

1. **BUDDY:** Animated companion faces with multiple blink/glance patterns and expressions (`Normal`, `Happy`, `Heart`, `Surprised`, `Sleepy`, `Angry`, `Love`, `Cool`, `Dizzy`).
2. **DINO:** Endless runner with jumping, running leg animation, and varied cacti.
3. **FLAPPY:** Side-scrolling obstacle game with a wide gap and smooth physics.
4. **DODGE:** Two-lane obstacle avoidance with gradually increasing speed.
5. **CATCH:** Moving basket game to catch falling blocks.
6. **DICE:** Single-angle 3D cube rolling `1` to `6` pips on the front face.
7. **COIN:** Coin flip animation landing on `HEADS` or `TAILS`.
8. **REFLEX:** Reaction-time test measuring response speed in milliseconds (`ms`).
9. **BREATHE:** Guided `INHALE` / `EXHALE` breathing circle animation.

## Arduino IDE Setup

1. Install **Adafruit GFX Library** and **Adafruit BusIO** and **Adafruit SSD1306** via Library Manager.
2. Select board **ESP32C3 Dev Module** and set **USB CDC On Boot: Enabled**.
3. Compile and upload to your ESP32-C3 SuperMini.
