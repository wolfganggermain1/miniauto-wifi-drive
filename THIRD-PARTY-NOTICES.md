# Third-party code and notices

The MIT licence in [LICENSE](LICENSE) covers the work written for this project.
Some parts come from other people. This page says which, so nobody is misled.

## Hiwonder

The car is a Hiwonder miniAuto, and the car program started from the `app_control`
example that Hiwonder supplies with the kit (its header reads "Copyright (c) 2024",
author at hiwonder.com, with no licence text).

| File | Where it comes from |
|---|---|
| `car_control/Ultrasound.cpp`, `car_control/Ultrasound.h` | Hiwonder's driver for their ultrasonic sensor, as supplied in `app_control`. One line was changed and is marked in the file (a failed read now returns 0 instead of a leftover value). |
| `car_control/car_control.ino` | Our program. The pin numbers, the battery formula and the functions `PWM_Out` and `Motors_Set` follow Hiwonder's `app_control.ino` (with two fixes, listed at the top of the file). `Velocity_Controller` keeps Hiwonder's name but its maths was rewritten. (On the `follow-line` branch: the line sensor's address, register and bit meaning were taken from Hiwonder's miniAuto lesson 6.7, "Line Following". The code that reads it is ours.) |

These Hiwonder parts are included, with credit, so that the car program builds as
it stands. **They remain Hiwonder's and are not covered by this repository's MIT
licence.** If you are from Hiwonder and would like this handled differently,
please open an issue and it will be changed.

Not included, on purpose:

- Hiwonder's original firmware for the AI module. Make your own backup before
  flashing (see [docs/003-build-and-flash.md](docs/003-build-and-flash.md)).
- Hiwonder's `app_control` example itself, and the FastLED copy shipped with it.

The pin numbers of the AI module (screen, touch, camera, sound, buttons, car cable)
were worked out from our own module's original firmware and then checked on the
real hardware. They are facts about the board; the code that uses them is ours.

## Small things

- The 5x7 dot font tables in `robot_wifi/robot_wifi.ino` and `kids_demo/kids_demo.ino`
  are the common 5x7 character shapes used in many small-display projects.

## Libraries used when building (not included here)

Each is under its own licence:

- Arduino AVR core 1.8.8 with Wire, EEPROM and SoftwareSerial (LGPL 2.1)
- Arduino Servo library 1.3.0 (LGPL 2.1)
- Arduino core for ESP32 4.0.0 (LGPL 2.1), built on Espressif's ESP-IDF and
  esp32-camera (Apache 2.0)
- pyserial, for the small Python helpers (BSD 3-Clause)
- Playwright, only for the page tests in `tools/page-tests/` (Apache 2.0)

The host tests in `tools/host-sim/` build `car_control/Ultrasound.cpp` (Hiwonder's,
see above) from where it already is. They add no Hiwonder file. The stand-in headers
in `tools/host-sim/uno/stub/` are ours: they are not copies of the Arduino headers.

## Names

"Hiwonder" and "miniAuto" are Hiwonder's names. This is a school project. It is
not made, endorsed or supported by Hiwonder.
