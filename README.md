# miniAuto Wi-Fi Drive

Drive a Hiwonder miniAuto robot car from any phone. No app, no cable, no computer.

The car's screen module (an ESP32-S3) makes its own Wi-Fi network. A phone joins it,
opens a web page, and that page drives the car. The car keeps its own safety rules:
driven by hand, it only moves while somebody is holding a button.

<img src="docs/images/drive-page.png" width="270" alt="The drive page as a phone shows it">

*The drive page. (Shown on a computer with example readings.)*

> **The `follow-line` branch is not on the car yet.** It adds a Follow line button
> and a redesigned phone page. It has been reviewed and tested on a computer, but it
> has not been loaded or tried on the car. `main` is what is on the car. See
> [docs/009](docs/009-follow-line-and-new-page.md).

It was built in three days in December 2026 at a secondary school in Seychelles.
Children are around this car, so most of the work went into stopping, not going.

## What it does

- **Hold to drive.** Eight directions plus turn on the spot. Let go and it stops.
- **A red STOP** that works from every phone, at any time.
- **Self-driving.** The car wanders and steers away from obstacles. Start it from the
  phone, or by holding a hand in front of the sensor. Three beeps before it moves.
- **Avoid brake.** With it on, the car refuses to drive forward into something closer
  than 20 cm.
- **Readings.** Distance, battery and what the car is doing.
- **Extras.** Gripper, sensor light colour, a photo from the camera.
- **Set-up tools.** A wheel test (one wheel at a time) and a straight-line trim.
- **A face.** Cartoon eyes on the screen look where the car is going. Tap the screen
  and it shows the Wi-Fi name, the password and the address to open. Either button
  on the module takes a photo and shows it on the screen.
- **Several phones.** Up to four can join. One drives at a time. STOP works from all.

## What you need

- A Hiwonder miniAuto: Arduino Uno, Hiwonder expansion board, four mecanum wheels,
  the ultrasonic sensor with lights.
- The Hiwonder AI module: the ESP32-S3 board with screen, touch, camera and speaker,
  and its 5-pin cable to the car.
- Optional: the gripper servo.
- A computer with [arduino-cli](https://arduino.github.io/arduino-cli/) or the Arduino
  IDE, and two USB cables. A computer is only needed to load the programs.

## Quick start

Full steps, with the traps we fell into, are in
[docs/003-build-and-flash.md](docs/003-build-and-flash.md). In short:

1. **Get the code:** `git clone https://github.com/wolfganggermain1/miniauto-wifi-drive.git`
2. **Back up the module's original firmware** (once), so you can always go back.
3. **Choose a Wi-Fi password:** copy `robot_wifi/wifi_settings.example.h` to
   `robot_wifi/wifi_settings.h` and put your own password in it.
4. **Switch the car's battery off.** Every upload is done with the battery off.
5. Load `car_control` onto the Arduino Uno.
6. Load `robot_wifi` onto the screen module (use the USB-C socket that shows up as
   `usbmodem`, not `usbserial`).
7. **Lift the car so the wheels are in the air.** Switch the battery on. Join the
   Wi-Fi `miniAuto` on a phone and open `http://192.168.4.1`.
8. Do the checks in [docs/005-safety-and-testing.md](docs/005-safety-and-testing.md).
   Only then put it on the floor.

## How it fits together

```
 PHONE (browser)             SCREEN MODULE (ESP32-S3)            CAR (Arduino Uno)
 ----------------            -------------------------           ------------------
 drive page    --- Wi-Fi --> port 80: the page, the photo
 hold a button = "go"        port 81: commands and status
 every 0.15 s                hands over ONE command     <-- asks 20 times a second
                             gets the readings          <-- sends 4 times a second
                             eyes, touch, camera                 motors, sensor, buzzer,
                                                                 gripper, self-driving,
                                                                 0.5 s watchdog
                             \_______ the car's sensor cable (I2C) _______/
```

The module's cable only carries the car's sensor bus (I2C), so everything goes over
that: the car asks the module "anything for me?" twenty times a second. If the phone
stops asking, the module has nothing to hand over, and the car's own watchdog stops
the wheels within about half a second. [docs/004-how-it-works.md](docs/004-how-it-works.md)
has every command and number.

## What is in each folder

| Folder | What it is |
|---|---|
| `car_control/` | The car program (Arduino Uno): driving, watchdog, avoid brake, self-driving, gripper, the link to the module. |
| `robot_wifi/` | The screen module program (ESP32-S3): Wi-Fi, the drive page (`page.h`), the face, the camera, the link to the car. **This is the main one.** |
| `robot_face/` | The face only (eyes and camera, no Wi-Fi). The first module program; `robot_wifi` grew out of it. |
| `kids_demo/` | An offline showcase for the module: magic mirror, music paint, shout meter. No car needed. |
| `link_probe/` | The tool that found out what the module's cable carries. Useful if your board differs. |
| `control_panel/` | A control panel that runs on a Mac and drives the car over USB. The first way we drove it. |
| `ble_bridge/` | A small Mac app that links the control panel to the car's Bluetooth module. |
| `backup/` | The script that puts the module's original firmware back. |
| `tools/` | Three small scripts: two for talking to the boards over USB, one for uploads that hang. On the `follow-line` branch also `page-tests/` and `host-sim/`: tests that run on a computer, without the car. |
| `docs/` | Everything written down. Start below. |

## The documents

| Read this | When you want to |
|---|---|
| [001 Experience report](docs/001-experience-report.md) | Know the story: what we built, what went well, what was hard. |
| [002 Hardware and wiring](docs/002-hardware-and-wiring.md) | Plug things in the right place. Every pin is listed. |
| [003 Build and flash](docs/003-build-and-flash.md) | Load the programs onto the two boards. |
| [004 How it works](docs/004-how-it-works.md) | Change the code: every command, message and timing. |
| [005 Safety and testing](docs/005-safety-and-testing.md) | Check the car before children use it. |
| [006 Troubleshooting](docs/006-troubleshooting.md) | Fix something that is not working. |
| [007 Roadmap](docs/007-roadmap.md) | See what is next and what is still open. |
| [008 Review record](docs/008-review-record.md) | See what the code review found and what was done about it. |
| [009 Follow line and the new page](docs/009-follow-line-and-new-page.md) | Try the `follow-line` branch: what it adds, what was tested and what was not. **Not on the car yet.** |

If you want to keep building on this, read [CONTRIBUTING.md](CONTRIBUTING.md) first.
It is one page.

## Safety first

- Uploads with the battery **off**. If an upload fails, the car must not drive until
  one succeeds.
- New code is tried with the **wheels in the air** first, then on the floor.
- Keep speeds low. `MAX_SPEED` in `wifi_settings.h` is 40 % and should stay low.
- The switch on the car always stops it.
- The speed limit and the STOP rules protect the **phone page**. The Mac control panel
  talks straight to the car and is not held to them: its slider goes to 100 %.

## Where it stands

Checked on the real car on 5 December 2026: driving from a phone, stopping when the
button is let go, self-driving with its countdown, the gripper, and the link between
the two boards. Line following is being built now. Not every button has been through
a formal check yet (four phones at once, for example): what was checked and what was
not is listed in [docs/005](docs/005-safety-and-testing.md) and
[docs/007](docs/007-roadmap.md).

## Credit

- **Hiwonder** made the car, the sensors and the AI module, and wrote the example
  code the car program started from.
- The programs and these documents were written with **Claude** (Anthropic's AI
  model, working through Claude Code), directed by Mr Germain, who did every test
  on the real car. The phone build that is on the car now had to pass a three-part
  review before it was loaded. The record is in [docs/008](docs/008-review-record.md).

## Licence

MIT, see [LICENSE](LICENSE). A few files are Hiwonder's and stay theirs: see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). This is a school project, not a
Hiwonder product.
