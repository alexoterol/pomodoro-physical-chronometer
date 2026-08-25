# Physical Pomodoro Chronometer

An Arduino Uno–based physical timer that implements the [Pomodoro technique](https://en.wikipedia.org/wiki/Pomodoro_Technique): study/break cycles with an on-device menu, an I2C LCD, a servo-driven phase flag, an 8×8 LED matrix, status LEDs and a buzzer alarm — with the configuration saved permanently to EEPROM.

## Table of contents

- [Overview](#overview)
- [Features](#features)
- [Hardware used](#hardware-used)
- [Wiring and pin configuration](#wiring-and-pin-configuration)
- [Component configuration details](#component-configuration-details)
- [Required libraries](#required-libraries)
- [Repository structure](#repository-structure)
- [Getting started](#getting-started)
- [Usage](#usage)
- [Default settings](#default-settings)
- [How this project was built](#how-this-project-was-built)
- [Debugging](#debugging)
- [License](#license)

## Overview

The device cycles through **study** and **break** phases (with a **long break** every few sessions), the same way the standard Pomodoro technique works, but entirely on a physical Arduino build instead of an app:

- The **LCD** shows the current phase and a MM:SS countdown, plus a progress bar for the phase and a session counter.
- A **servo** rotates a small flag/pointer to a different position depending on the phase, and gives it a quick "shake" one minute before the phase ends.
- An **8×8 LED matrix** plays a small decorative animation while a session is running.
- A **buzzer** loops a calm tune throughout each study session and plays a short alarm riff when a break starts.
- Two **LEDs** (red/green) give an at-a-glance status of whether you're studying or on a break.
- All settings (durations, sessions per cycle) are configurable from the device itself and persisted in **EEPROM**, so they survive a power cycle.

## Features

- Two-screen main menu (**Start** / **Configure**) navigated with three buttons.
- Guided configuration flow for 5 settings (durations, sessions per cycle, and a music on/off toggle), each clamped to a sensible min/max range.
- Full Pomodoro state machine: `study → short break → study → ... → long break`, looping indefinitely.
- Flicker-free LCD updates (no `lcd.clear()` per tick, no dynamic `String` allocation).
- A 10-segment LCD progress bar for the current phase, plus `sessions/total` counter.
- Rotating LED matrix icons with a *Berserk* / geek-culture theme (skull, sword, brand/eye, hawk wings, inverted cross, space invader, ghost, heart).
- Music from *Undertale* on the buzzer: a calm excerpt of "Home" loops non-blocking for the whole study session (independent of the LCD countdown and the matrix animation), and the "Megalovania" riff plays once when a break starts. A distinct beep also confirms when settings are saved.
- A one-minute-remaining physical warning (servo shake).
- Pause/resume support mid-session, plus a way to cancel a running Pomodoro and return to the main menu.
- Music can be turned off entirely from the **Configure** menu, for silent operation.
- Optional serial debug mode for verifying button wiring.

## Hardware used

| Component | Notes |
|---|---|
| Arduino Uno | Main controller |
| 16×2 character LCD + I2C backpack (PCF8574T) | Address `0x27` |
| 8×8 LED dot-matrix module (MAX7219 driver) | Single module (`1` in the `LedControl` constructor) |
| Micro servo (e.g. SG90) | Drives the phase flag/pointer |
| Buzzer (active or passive) | Driven with `tone()` / `noTone()` |
| 3× momentary push buttons | SELECT, UP, DOWN |
| 2× LEDs (red, green) | Study / break status indicators |
| 2× 220 Ω resistors | Current-limiting resistors for the two status LEDs |
| Breadboard + jumper wires | — |
| *(Recommended)* external 5V supply | For the servo — see the power note below |

## Wiring and pin configuration

This is the wiring used by the final sketch, [`pomodoro_alarm/pomodoro_alarm.ino`](pomodoro_alarm/pomodoro_alarm.ino):

| Component | Arduino pin(s) | Details |
|---|---|---|
| LCD 16×2 (I2C) | `SDA → A4`, `SCL → A5` | Plus `VCC → 5V`, `GND → GND`. I2C address `0x27` |
| Button SELECT | `A0` | Internal pull-up, **no external resistor** — other leg to `GND` |
| Button UP | `A1` | Same wiring as SELECT |
| Button DOWN | `A2` | Same wiring as SELECT |
| Buzzer | `D7` (`+`) | `GND` (`-`) |
| Servo (phase flag) | `D9` (signal) | Plus `5V` / `GND` (see power note below) |
| LED matrix (MAX7219) | `DIN → D10`, `CLK → D13`, `CS → D8` | Plus `VCC → 5V`, `GND → GND` |
| Red LED (studying) | `D4` | Through a 220 Ω resistor to `GND` |
| Green LED (on break) | `D5` | Through a 220 Ω resistor to `GND` |

```mermaid
graph LR
    UNO["Arduino Uno"]

    UNO -->|A0| SELECT["Button: SELECT"]
    UNO -->|A1| UP["Button: UP"]
    UNO -->|A2| DOWN["Button: DOWN"]

    UNO -->|"A4 (SDA) / A5 (SCL)"| LCD["16x2 LCD - I2C, 0x27"]

    UNO -->|D7| BUZZER["Buzzer"]

    UNO -->|D9| SERVO["Servo - phase flag"]

    UNO -->|"D10 DIN / D13 CLK / D8 CS"| MATRIX["8x8 LED Matrix - MAX7219"]

    UNO -->|D4| LEDR["Red LED - studying (220R)"]
    UNO -->|D5| LEDG["Green LED - break (220R)"]
```

> **⚠️ Servo power note:** if the servo jitters or moves without enough force, power it from an **external 5V source** instead of the Arduino's own 5V pin. During development, powering it directly from the Arduino caused it to overheat — the final sketch also `attach()`s the servo only while it needs to move and `detach()`s it right after, to reduce load while idle.

## Component configuration details

**LCD (`LiquidCrystal_I2C`)**
- Object: `LiquidCrystal_I2C lcd(0x27, 16, 2);`
- Three custom 5×8 characters are defined with `lcd.createChar()`: an up arrow and a down arrow (shown during configuration to hint that UP/DOWN change the value), and a solid block (used to draw the progress bar).
- The screen is never wiped with `lcd.clear()` during normal updates; each line is instead rewritten padded to 16 characters with spaces. This avoids visible flicker and a memory-fragmentation bug an earlier `String`-based version had (the displayed time would freeze after the first second).

**Buttons (SELECT / UP / DOWN)**
- `pinMode(pin, INPUT_PULLUP)` — pressed reads `LOW`, released reads `HIGH`, no external resistors needed.
- Custom "stability" debounce: a pin change is only accepted once the raw reading has stayed constant for `DEBOUNCE_MS = 50 ms`. This is more resistant to electrical noise than only checking "time since the last accepted change".
- Uncommenting `#define DEBUG_BOTONES` at the top of the sketch prints the three raw button states over Serial (9600 baud) once per second — useful to confirm wiring without relying on the app logic.

**Buzzer**
- Driven with `tone()` / `noTone()` on pin `D7`. Both tracks are from *Undertale* (Toby Fox).
- **Study sessions** get a continuous, non-blocking loop of a two-phrase, "Home"-inspired tune (24 notes) instead of a one-shot chime. `entrarAFase()` starts it (`iniciarMelodiaEstudio()`) the moment a study phase begins and stops it (`detenerMelodiaEstudio()`) the moment it ends; while running, `loop()` calls `actualizarMelodiaEstudio()` every iteration, advancing a small sounding/resting state machine — each note plays for its full duration, then goes silent for `GAP_ESTUDIO_MS` (30 ms) before the next one starts, so consecutive notes are heard as distinct notes instead of one continuous pitch-sliding tone. It never calls `delay()`, so it runs independently of (and never blocks) the LCD countdown or the LED matrix animation. Pausing (`SELECT`) silences it immediately and resumes on the same note when unpaused.
- **Breaks** get a one-shot alarm instead: the opening riff of "Megalovania" — D4, D4, D5, A4, G#4, G4, F4, D4, F4, G4 — played with the original blocking `tone()` + `delay()` loop, since it's brief and only fires once per transition.
- Settings-saved confirmation: a short, unrelated 2-note G5 → C6 beep.
- Both the "Home" loop and the "Megalovania" riff check the **Music** setting (`config.musica`) and do nothing when it's off; the save-confirmation beep always plays regardless, since it's UI feedback rather than music.

**Servo (phase flag)**
- `Servo` library on pin `D9`.
- `0°` = study phase, `90°` = break phase (short or long).
- One-minute-remaining warning: three quick +20° "shake" pulses around the current base angle.

**LED matrix (`LedControl`, MAX7219)**
- `LedControl matriz(DIN=10, CLK=13, CS=8, 1);` — one daisy-chained module.
- `matriz.setIntensity(0, 8)` sets brightness; `matriz.shutdown(0, false)` wakes the driver from its power-saving state.
- While a session is running, it loops every 2 seconds through eight 8×8 glyphs stored in `PROGMEM` — a skull, a sword, a stylized eye (brand of sacrifice), hawk wings, an inverted cross, a space invader, a ghost and a heart — purely as a decorative "running" indicator with a *Berserk* / geek-culture theme.
- A row-by-row wipe animation plays once at startup as a welcome effect.

**Status LEDs**
- Red (`D4`) is on while studying, green (`D5`) is on during any break — exactly one is `HIGH` at a time, based on the current phase.

**EEPROM (persisted configuration)**
- Address `0` stores a "magic byte" (`0xA6`) used to detect whether valid settings were ever saved.
- Address `1` onward stores the `Configuracion` struct (study minutes, break minutes, sessions per cycle, long-break minutes, music on/off) via `EEPROM.put` / `EEPROM.get`.
- On first boot (or a blank Arduino where the magic byte isn't found), the sketch loads hardcoded defaults and immediately saves them. The magic byte is bumped every time a field is added to `Configuracion`, so a board with settings saved under an older, differently-sized struct falls back to defaults instead of reading garbage into the new field.

## Required libraries

Install these from the Arduino IDE's **Library Manager** (`Sketch → Include Library → Manage Libraries…`):

| Library | Author | Used for |
|---|---|---|
| `LiquidCrystal_I2C` | Frank de Brabander | Driving the 16×2 LCD over I2C |
| `LedControl` | Eberhard Fahle | Driving the MAX7219 LED matrix |

The rest (`Wire`, `Servo`, `EEPROM`, `avr/pgmspace`) ship with the standard Arduino AVR core and don't need to be installed separately.

## Repository structure

```
.
├── pomodoro_alarm/           # Final, complete sketch — this is the one you flash
│   └── pomodoro_alarm.ino
├── tests/                    # Standalone sketches used to validate one component at a time
│   ├── test_lcd/             # First LCD sanity check (generic parallel-wired example)
│   ├── test_botones/         # SELECT / UP / DOWN button reading
│   ├── test_buzzer/          # Buzzer alarm pattern
│   ├── test_servo/           # Servo phase positions
│   └── test_matriz/          # MAX7219 LED matrix
├── .gitignore
└── README.md
```

Each sketch lives in its own folder named after the `.ino` file, as required by the Arduino IDE.

## Getting started

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Install the two third-party libraries listed above via the Library Manager.
3. Wire the circuit as described in [Wiring and pin configuration](#wiring-and-pin-configuration).
4. *(Optional but recommended)* Flash the sketches under [`tests/`](tests/) one at a time first to confirm each component individually — this is also how the project itself was originally built and debugged.
5. Open [`pomodoro_alarm/pomodoro_alarm.ino`](pomodoro_alarm/pomodoro_alarm.ino) in the Arduino IDE.
6. Select **Board → Arduino Uno** and the correct **Port**.
7. Upload the sketch.

## Usage

| Screen | UP / DOWN | SELECT |
|---|---|---|
| Main menu | Toggle between **Start** and **Configure** | Confirm the highlighted option |
| Configure | Increase / decrease the current value (clamped to its min–max range) | Confirm and move to the next setting; after the last one, saves to EEPROM and returns to the menu |
| Running | — | Pause |
| Paused | `UP`: cancel the Pomodoro and return to the main menu | Resume |

While running, SELECT only pauses/resumes — there's no way to cancel mid-session by accident. To cancel, pause first (`SELECT`), then press `UP`; the LCD shows an `UP=Cancelar` hint on the second line while paused as a reminder. Canceling resets the session counter, turns off both status LEDs, clears the LED matrix and stops any music, then returns to the main menu.

## Default settings

Used the first time the device boots (or after an EEPROM reset), and adjustable from the **Configure** menu:

| Setting | Default | Range |
|---|---|---|
| Study duration | 25 min | 5–90 min |
| Break duration | 5 min | 1–30 min |
| Sessions before a long break | 4 | 2–8 |
| Long break duration | 15 min | 5–45 min |
| Music | On | On / Off |

## How this project was built

The project was built incrementally, one component at a time, before integrating everything into the final sketch:

1. **LCD** ([`tests/test_lcd`](tests/test_lcd)) — a first sanity check that an LCD could be driven at all, using a generic parallel-wired example (`LiquidCrystal` on pins 2–7). This wiring was immediately superseded by an I2C backpack (only `SDA`/`SCL`) for the rest of the project.
2. **Buttons** ([`tests/test_botones`](tests/test_botones)) — validated reading SELECT/UP/DOWN. This test originally used external 10 kΩ pull-down resistors (`INPUT` mode, pressed = `HIGH`); the final circuit switched to the Arduino's **internal pull-ups** instead (`INPUT_PULLUP`, pressed = `LOW`), removing the need for any external button resistors.
3. **Buzzer** ([`tests/test_buzzer`](tests/test_buzzer)) — confirmed the alarm beep pattern, already using the internal pull-up button wiring carried into the final build.
4. **Servo** ([`tests/test_servo`](tests/test_servo)) — confirmed the flag rotates between the study (0°) and break (90°) positions on each SELECT press. This is where the servo overheating issue (see the power note above) came up.
5. **LED matrix** ([`tests/test_matriz`](tests/test_matriz)) — confirmed the MAX7219-driven 8×8 matrix, originally lighting up one column per completed session.
6. **Final integration** ([`pomodoro_alarm/pomodoro_alarm.ino`](pomodoro_alarm/pomodoro_alarm.ino)) — combined all of the above into one state machine (menu → configure → run → pause) and added the refinements that only make sense once everything works together:
   - Replaced `String`-based LCD updates (which fragmented memory and eventually froze the on-screen time) with fixed `char` buffers and `snprintf`.
   - Stopped calling `lcd.clear()` on every tick in favor of overwriting each line padded with spaces, removing the flicker.
   - Repurposed the LED matrix to loop through decorative glyphs during a session instead of session-count columns — the session count moved to a new LCD progress bar instead.
   - Added the 10-segment LCD progress bar (`[###-------] 2/4`) using a custom solid-block character.
   - Added the ascending "8-bit" melody on phase changes and a distinct beep for saved settings.
   - Added the one-minute-remaining servo "shake" warning.
   - Added a welcome screen and a matrix wipe animation on boot.
   - Centralized every phase transition into a single `entrarAFase()` function (duration, servo position, LEDs) after finding the same logic block duplicated three times and slowly drifting out of sync with itself.
   - Added EEPROM-backed configuration with a magic-byte check, so settings survive a power cycle.
   - Simplified SELECT to only pause/resume during a session — an earlier "hold to exit to the menu" behavior was deliberately removed so a running cycle can no longer be interrupted back to the main menu.

## Debugging

Uncomment this line near the top of `pomodoro_alarm.ino`:

```cpp
#define DEBUG_BOTONES
```

This prints the raw state of the three buttons over Serial (9600 baud) once per second, to confirm they're wired correctly independently of the menu logic.

## License

No license file is included yet. Until one is added, the code defaults to standard copyright (all rights reserved) — add a `LICENSE` file (e.g. [MIT](https://choosealicense.com/licenses/mit/)) if you want to explicitly allow others to reuse or modify this project.
