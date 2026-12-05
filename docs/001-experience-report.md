# Driving the Hiwonder miniAuto from a phone

**Experience report, 5 December 2026.** Wolfgang Germain, Computer Science and ICT teacher, Seychelles.

## In short

We took a Hiwonder miniAuto car with the AI screen module and, in three days, made it
drive from a phone's web browser over the module's own Wi-Fi. No app, no cable, no
computer. The car also drives itself, brakes for obstacles and has a friendly face.
Children are around this car, so safety came first. This report says what went well,
what was hard, and what would help the next school. Everything we made is open source:
https://github.com/wolfganggermain1/miniauto-wifi-drive

## What we built

<table>
<tr>
<td width="62%" valign="top">

- **Phone driving.** Join the car's Wi-Fi, open one web page, hold a button to drive.
  Let go and it stops.
- **A red STOP** that works from every phone.
- **Self-driving.** The car wanders and steers away from obstacles. It beeps three
  times before it moves.
- **Avoid brake.** Switched on, it will not drive forward into something closer
  than 20 cm.
- **Live readings.** Distance, battery, what the car is doing.
- **Gripper, sensor lights and camera** from the same page.
- **A face.** Cartoon eyes on the screen look where the car is going. Tap the screen
  and it shows how to connect.
- **Set-up tools.** Test one wheel at a time. Trim it to drive straight.

</td>
<td width="38%" valign="top" align="center">
<img src="images/drive-page-top.png" width="190" alt="The top of the drive page on a phone"><br>
<em>The top of the drive page.</em>
</td>
</tr>
</table>

Two programs do the work. One runs on the car's Arduino Uno. The other runs on the
AI module (ESP32-S3). They talk over the car's sensor cable.

## What went well

- **The car is forgiving.** It came through many uploads and a servo plugged into a
  sensor port.
- **Standard boards.** An Arduino Uno and an ESP32-S3 mean free, standard tools. We
  could write our own programs for both.
- **The sensor with lights.** Distance and two coloured lights on one cable. We use
  the lights to show what the car is about to do: blue for "get ready", green for
  "driving", red for "avoiding".
- **The AI module.** Screen, touch, camera, speaker and Wi-Fi in one small board.
- **The example program.** Hiwonder's `app_control` gave us the motor pins and the
  wheel maths to start from.
- **Mecanum wheels.** Sliding sideways and turning on the spot make it fun to drive.

## What was hard

**1. What does the module's cable carry?** We could not find a pin map for the AI
module. We found the pins by studying the module's original firmware, then checked
the real cable with a small probe program. The answer: the cable carries the sensor
bus (I2C) only, on GPIO 38 and GPIO 48, shared with the ultrasonic sensor. The car's
serial data does not reach the module. So our driving commands travel over the
sensor bus: the car asks the module "anything for me?" twenty times a second. It
works well, but it took time to find out.

**2. Two USB-C sockets.** The module has two. Only one accepts a new program. They
look the same. We lost time on this.

**3. Where does the gripper plug in?** The servo plug fits three of the four holes of
a sensor port, and it looks right there. It is wrong: that port is the sensor bus.
The small white socket marked `S + -` is too small for the plug. The right place is
the 3-pin header marked `- 5V S`.

<table>
<tr>
<td align="center"><img src="images/servo-plug-in-sensor-port.jpg" width="215" alt="Servo plug in a sensor port"></td>
<td align="center"><img src="images/servo-plug.jpg" width="210" alt="The servo plug"><br><br><img src="images/servo-header-5v-s.jpg" width="135" alt="The header marked - 5V S"></td>
</tr>
<tr>
<td align="center"><em>Wrong: the servo plug in a sensor port. It fits, and it looks right.</em></td>
<td align="center"><em>The plug, and the header where it belongs.</em></td>
</tr>
</table>

**4. Which motor goes in which socket?** We plugged the motors in with the car upside
down. That swaps left and right: forward and back came out swapped, while turning
still looked fine. A wheel test in our program (one wheel at a time) sorted it out.

**5. The Bluetooth module.** On our car it sends data to the phone, but nothing the
phone sends ever reaches the car. Not one byte. We could not fix it in software, so
we moved to Wi-Fi.

**6. A twitching gripper.** The gripper gave a small jerk again and again. The cause:
sending data to the Bluetooth module (software serial) switches interrupts off for
almost a millisecond per byte, and that stretched the servo's pulse. We now send
those bytes only in the quiet part of the servo's cycle. The twitch is gone.

## Three small things in the example code

We found these while reading `app_control.ino` and the ultrasonic library. We fixed
them in our copy. They may be useful to Hiwonder's engineers.

1. **`Motors_Set`:** the loop is written `for(uint8_t i; i < 4; ++i)`. The counter
   `i` is never set to 0.
2. **`PWM_Out`:** with the power at 0 %, a very short pulse can still get through
   once in each cycle. A stopped car can twitch or creep. We hold the pin low when
   the power is 0.
3. **`GetDistance`:** when a reading fails, the function returns a leftover value.
   We return 0, and treat 0 as "no reading".

## What would help the next school

| It would help to have | Because |
|---|---|
| A pin map of the AI module: cable, screen, camera, buttons | We had to work it out ourselves. |
| Labels on the two USB-C sockets | Only one of them loads programs. |
| A picture showing where the gripper servo plugs in | The plug fits the wrong port. |
| A picture of the motor sockets: M1 front left, M2 back left, M3 front right, M4 back right | It is easy to mirror them. |
| A licence note on the example code | So schools can share their projects with Hiwonder's files included. |
| The line sensor's I2C address and data format | Line following is our next step. |

## How we worked

The hands were a teacher's. The code was written by an AI assistant (Claude, made by
Anthropic). The teacher plugged, switched on, pressed and said in plain words what
the car did. The assistant wrote the programs, loaded them, and asked for the next
test. A few rules kept it safe:

- Wheels in the air first. Then the floor.
- Battery off for every upload.
- Low speed: 40 % at most from the phone.
- Never remove a working feature. Add on top.
- For the full phone build: no code on the car before it passes a review.

The review used three more AI roles. One hunts for faults. One tries to prove the
first one wrong. One is the referee. In the first round they raised 90 points; 70
were real, and one was serious: a STOP pressed on a second phone did not hold. It
was fixed, and the code passed in the third round.

## Some numbers

| | |
|---|---|
| The car asks the module for a command | 20 times a second |
| A "go" older than this is thrown away | 0.15 s |
| The wheels stop after the last command | about half a second |
| Self-driving | 35 % forward, three beeps first, 3 minutes at most |
| Program sizes | car: 17 KB of 32 KB. Module: 1.2 MB |
| Time | three days, 3 to 5 December 2026 |

## Questions for the Hiwonder team

1. May we share our project with Hiwonder's example files in it (the ultrasonic
   library and the motor code), with credit to Hiwonder?
2. What is the line sensor's I2C address, and what does it send?
3. Is there an official pin map for the AI module? Is its cable meant to carry
   serial data as well? The original firmware listens on GPIO 44, but on our car
   that wire is silent.
4. Is there a simple way to test whether a Bluetooth module is faulty?

Thank you to Hiwonder for a kit that a school can really build on.

---

*The programs and the full documents (wiring, how to build, how it works, safety
checks, troubleshooting and the review record) are at https://github.com/wolfganggermain1/miniauto-wifi-drive*

*This report was written by Mr Germain's AI agent (Claude) from the project's
working notes. Mr Germain did every test on the real car.*
