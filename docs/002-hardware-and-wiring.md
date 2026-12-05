# 002 Hardware and wiring

What plugs in where, and every pin the programs use.

## The parts

| Part | What it is | Note |
|---|---|---|
| Car | Hiwonder miniAuto: an Arduino Uno with Hiwonder's expansion board on top, four motors with mecanum wheels, a buzzer | Ours has a genuine Arduino Uno. A compatible board should behave the same; we have not tried one. |
| Distance sensor | Hiwonder ultrasonic sensor with two coloured lights | I2C, address `0x77` |
| Screen module | Hiwonder AI module: ESP32-S3 with a 320 x 240 screen, touch, camera, speaker, two buttons | 16 MB flash, PSRAM |
| Gripper | A standard hobby servo | Optional |
| Bluetooth module | Hiwonder's serial Bluetooth radio | Optional. On our car it can send but never receives (see [006](006-troubleshooting.md)) |
| Line sensor | Plugged into a sensor port | Not used by the code yet (see [007](007-roadmap.md)) |

## Front, left and right

The **front** is the end with the ultrasonic sensor. **Left** and **right** are as if
you were sitting in the car, looking forward.

## Motor sockets M1 to M4

The expansion board has four motor sockets, labelled M1 to M4.

| Socket | Wheel | Motor number in the code |
|---|---|---|
| M1 | front left | 0 |
| M2 | back left | 1 |
| M3 | front right | 2 |
| M4 | back right | 3 |

Check it with the **wheels in the air**:

1. Open the page, then **Set-up: wheel test and straight line**. Each button there
   spins one wheel. Front left should spin the front-left wheel, and so on.
2. Hold the **up arrow**: all four wheels roll forward.
3. Hold **Turn left**: the left wheels roll backward, the right wheels forward.

> **Trap we fell into.** We plugged the motors in with the car upside down. That
> swaps left and right, so forward and back came out swapped while turning still
> looked fine. If "forward is back and back is forward", swap M1 with M3 and M2
> with M4. If the car "just spins", check these plugs first.

## The gripper servo

The servo goes on the **3-pin header marked `- 5V S`**. The program drives it on pin 5.

| Servo wire | Header pin |
|---|---|
| brown | `-` |
| red | `5V` |
| yellow | `S` |

<table>
<tr>
<td><img src="images/servo-plug.jpg" width="330" alt="The servo plug: brown, red, yellow"></td>
<td><img src="images/servo-header-5v-s.jpg" width="230" alt="The header marked - 5V S"></td>
</tr>
<tr>
<td>The servo plug.</td>
<td>The header it belongs on, marked <code>- 5V S</code>.</td>
</tr>
</table>

Two places it does **not** go:

- **Not** in a white 4-pin sensor port. The plug fits three of the four holes and
  looks right, but those pins are a sensor bus, not a servo output. This is what
  that mistake looks like:

  <img src="images/servo-plug-in-sensor-port.jpg" width="420" alt="Servo plug pushed into a 4-pin sensor port: wrong place">

- **Not** in the small white 3-pin socket marked `S + -`. A standard servo plug is
  too big for it.

## The white 4-pin sensor ports

Each one is `GND`, `5V`, `SDA`, `SCL`. They are all the **same** I2C bus (the Uno's
A4 and A5). Two things already live on that bus:

| Address | Device |
|---|---|
| `0x77` | the ultrasonic sensor |
| `0x55` | the screen module (when `robot_wifi` is running) |

Anything you add here shares the bus, so it must use a different address.

## The screen module's cable

The module's 5-pin cable gives it power from the car and connects it to that same
sensor bus. Nothing else:

| Module pin | Carries |
|---|---|
| GPIO 38 | I2C data (SDA) |
| GPIO 48 | I2C clock (SCL) |
| GPIO 44 | Nothing. The original firmware listens for serial data here, but on our car the wire is silent. |

So the car's serial reports never reach the module. That is why phone commands
travel over I2C (see [004](004-how-it-works.md)).

How we know: the pin numbers were read from our own module's original firmware and
then checked on the real cable with `link_probe/`, which watches the pins and
decodes what it sees. If your board is a different version, run `link_probe` first.

## The module has two USB-C sockets

| Socket shows up as | Use it for |
|---|---|
| `usbmodem...` (the ESP32-S3's own USB, ID `303A:1001`) | **Loading programs and USB commands. Use this one.** |
| `usbserial...` (a CH340 serial chip) | Nothing here. The loading tool could not connect through it. |

If loading fails with "cannot connect", move the cable to **the other hole**.
Turning the plug over changes nothing.

## Bluetooth module (optional)

Hiwonder's Bluetooth radio is a serial link (BLE service `FFE0`, characteristic
`FFE1`, 9600 baud on the car side). On our car its own header (pins 0 and 1)
never delivered a byte to the Uno, so it is wired with two jumpers instead:

| Radio pin | Uno pin |
|---|---|
| TX | D2 (the car listens) |
| RX | D4 (the car talks) |

Even so, on our unit only car-to-phone works: reports arrive, commands never do.
The Wi-Fi build does not need the radio at all.

## Every pin: Arduino Uno

| Pin | Used for |
|---|---|
| D0, D1 | USB serial, 9600 baud |
| D2 | Radio in (software serial). Hiwonder's example drives the board's coloured LED from this pin; this build does not use that LED. |
| D3 | Buzzer |
| D4 | Radio out (software serial) |
| D5 | Gripper servo |
| D10, D9, D6, D11 | Motor power for motors 0, 1, 2, 3. The pulses are made in software, in `loop()`. |
| D12, D8, D7, D13 | Motor direction for motors 0, 1, 2, 3 |
| A0 | Read once at start to seed the random numbers. Not used otherwise. |
| A3 | Battery voltage (reading x 0.02989 = volts) |
| A4, A5 | I2C data and clock: the sensor ports |

## Every pin: screen module (ESP32-S3)

| Pins | Used for |
|---|---|
| 47 (data), 21 (clock), 2 (select), 1 (data/command), 14 (backlight) | Screen: ST7789, 320 x 240 |
| 4 (SDA), 5 (SCL) | The module's own I2C bus: touch (FT6336, `0x38`), sound chip (ES8311, `0x18`), camera settings |
| 15 (clock), 6 (vsync), 7 (href), 13 (pixel clock), 11, 9, 8, 10, 12, 18, 17, 16 (data 0 to 7) | Camera |
| 45 (master clock), 39 (bit clock), 41 (word select), 42 (data out), 46 (amplifier on) | Speaker |
| 40 | Microphone data. Only `kids_demo` uses it. `robot_wifi` never reads the microphone. |
| 0, 43 | The two buttons. Either one takes a photo and shows it on the screen. |
| 38 (SDA), 48 (SCL) | The cable to the car (I2C, the module answers at `0x55`) |

## Power

- The car's switch turns the battery on and off. **Off for every upload.**
- With the battery off and the USB cables in, both boards still run, but the motors
  have no power. That is the safe way to test the link (see [005](005-safety-and-testing.md)).
- Self-driving will not start below 6.8 V. The page marks the battery reading as low below that.
