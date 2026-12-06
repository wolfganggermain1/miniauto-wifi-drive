# 004 How it works

Read this before you change the code. It lists every message that passes between the
phone, the screen module and the car, and the timing each one relies on.

> **On the `follow-line` branch.** This copy also describes Follow line and the new
> phone page. That code has been reviewed and tested on a computer. It has **not** been
> loaded onto the car. Everything about Follow line below says what the code is written
> to do, not what the car has been seen to do. See [009](009-follow-line-and-new-page.md).

## The three parts

| Part | Program | Job |
|---|---|---|
| Phone | `robot_wifi/page.h` (a web page) | Buttons. Sends what the finger is doing, shows the readings. |
| Screen module (ESP32-S3) | `robot_wifi/robot_wifi.ino` | Wi-Fi, two small web servers, decides who may drive, hands the car **one** command each time it asks. Also the face, touch and camera. |
| Car (Arduino Uno) | `car_control/car_control.ino` | Motors, sensor, buzzer, gripper, self-driving, Follow line, and the last word on safety: the watchdog. |

The idea that keeps it safe: **nothing is stored up.** The phone repeats "go" while a
finger is down. The module passes each "go" on once, and only while it is fresh. The
car moves only while fresh commands keep arriving. Break the chain anywhere (finger
lifted, page closed, Wi-Fi lost, module unplugged) and the car stops by itself.

## Why I2C

The module's cable carries only the car's sensor bus (see [002](002-hardware-and-wiring.md)).
On that bus the Uno is the one that speaks first, so:

- **Module to car:** the car *asks* the module for a command, 20 times a second.
- **Car to module:** the car *writes* its readings to the module, 4 times a second.

The module is device `0x55` on the bus. The ultrasonic sensor (`0x77`) shares it.
So does the line sensor (`0x78`), which the car reads only while Follow line or its
sensor test is on.

## The link, byte by byte

### The car asks (every 50 ms)

The car reads **18 bytes** from `0x55`.

| Byte | Value |
|---|---|
| first | `0xFF` always |
| next | `$`, the command, `$` (for example `$M|90|30|0$`), if one is waiting |
| rest | `0xFF` padding |

The car throws away every byte of `0x80` or more, so an empty answer is 18 bytes of
padding. Only a complete command from **one** read is run; a half-received one is
dropped. The longest command is 14 characters.

Rules that matter:

- The Uno gives up on a transfer after **3 ms** (`Wire.setWireTimeout(3000, true)`).
  The 18-byte read takes about 1.8 ms. **Do not make the answer longer.**
- If the module does not answer 20 times in a row, the car asks only twice a second,
  so a missing module costs nothing.
- The answer starts with `0xFF` so the data wire is left free if the car gives up early.
- Before each answer the module empties its send buffer. On the ESP32-S3 an answer
  the car gave up on would otherwise be sent again next time.

### What the module hands over, in order

Each time the car asks, the module gives **one** thing, the first that applies:

1. a wheel stop (the red STOP's stop is handed over three times)
2. "stop self-driving" (`X|0`, three times)
3. "stop Follow line" (`L|0`, three times)
4. a "go", if it is less than **150 ms** old (older: thrown away)
5. "start self-driving" (`X|1`), if less than **600 ms** old
6. "start Follow line" (`L|1`), if less than **600 ms** old
7. a setting (avoid brake, light, gripper, trim, or one typed over USB), if less than
   **1.5 s** old

Stops never expire. A stop of either mode also cancels a waiting start of the other,
and only one kind of start can be waiting. Everything else has an age limit, and each kind keeps only its
newest value. There is no queue, so nothing old can reach the car later.

### The car tells (every 250 ms)

The car writes **7 bytes** to `0x55`:

| Byte | Meaning |
|---|---|
| 0 | the letter `T` |
| 1, 2 | distance in mm (low byte, high byte) |
| 3, 4 | battery in mV (low byte, high byte) |
| 5 | flags, see below |
| 6 | straight-line trim (-30 to 30) |

Flags: bit 0 = the avoid brake is braking now; bits 1 to 3 = self-driving state
(0 to 5, table below); bit 4 = avoid brake is switched on; bit 5 = this self-driving
run was started from a phone.

Bits 6 and 7 = Follow line: 0 off, 1 following (the 3-second check counts as
following), 2 stopped: line sensor not found, 3 stopped: line lost. The car keeps
codes 2 and 3 for 5 s, then goes back to 0. An older car program leaves these bits 0.

### The car says why (only when Follow line has something to say)

The report above stays 7 bytes, because the module program now on the car accepts
only 6 or 7. So the reason goes in a second, separate write of **3 bytes** to `0x55`:

| Byte | Meaning |
|---|---|
| 0 | the letter `Y` |
| 1 | why Follow line last stopped, 0 to 8 (table below) |
| 2 | 1 = this run was started over the link (from a phone or the module's USB), 0 = at the car |

| Why | Meaning | Word on USB |
|---|---|---|
| 0 | on a command, or nothing to say | |
| 1 | end of the line (all four probes dark for 0.3 s) | `end` |
| 2 | something in the way | `blocked` |
| 3 | battery low | `battery` |
| 4 | line sensor not answering | `sensor` |
| 5 | line lost | `lost` |
| 6 | the distance sensor sees nothing | `blind` |
| 7 | three minutes are up | `time` |
| 8 | the module went quiet | `link` |

The car sends it when it changes and every 250 ms while a run is on or a reason is
being kept (5 s). It is never sent in the same pass of `loop()` as another transfer.
A write the module does not take is tried again 25 ms later. The last "nothing to
say" is repeated for about a second, then the car is silent again. An idle car sends
none. A module with the older program ignores a 3-byte write.

## Car commands

The same commands work from the USB cable (9600 baud), the Bluetooth radio and the
module. Each ends with `$`.

| Command | Does |
|---|---|
| `M\|angle\|speed\|turn$` | Drive. Angle 0 to 359 (90 = forward, 0 = right). Speed 0 to 100. Turn -100 to 100 (+ = left). Ends self-driving and the wheel test. Ends Follow line. |
| `W\|motor\|speed$` | Wheel test: spin one motor (0 to 3) alone, speed -100 to 100. Ends self-driving and Follow line. |
| `X\|1$`, `X\|0$` | Self-driving on (with the countdown), off. Either one ends Follow line. |
| `L\|1$`, `L\|0$`, `L\|2$` | Follow line on (three beeps over 3 s, standing still, first), off. `L\|2` = line sensor test: prints the probes 4 times a second for 60 s and never drives (`L\|0` ends it). Starting Follow line ends self-driving. |
| `A\|1$`, `A\|0$` | Avoid brake on, off. |
| `C\|r\|g\|b$` | Colour of the sensor's lights. `0\|0\|0` = off. |
| `G\|offset$` | Gripper angle, -90 to 90 from the middle. |
| `B\|n$` | Straight-line trim, -30 to 30. `+` slows the right wheels, `-` the left. Kept when the power is off. |

`M` and `W` feed the **watchdog**: if neither arrives for **500 ms**, the wheels stop.
Self-driving and Follow line feed it themselves while they are driving. When either
ends, nothing feeds it and the wheels stop as before.

What the car prints on USB and radio:

| Line | When |
|---|---|
| `CAR BOOT`, `CAR READY` | at start |
| `T <mm> <mV> <braking 0/1>` | every 250 ms |
| `S <state>` | each time the self-driving state changes |
| `B <n>` | at start, and when the trim is changed |
| `L <code> <probes> [<why>]` | Follow line: when it starts (after its first sensor read), when it stops, when a kept code runs out, and 4 times a second in the sensor test. Code as flag bits 6 and 7. Probes far left to far right, `1` = line, `----` = the sensor did not answer. Why = one of the words in the table above. Example: `L 0 1111 end`. |
| `R <count> <hex bytes>` | once a second, if any bytes arrived on USB or radio (for checking a radio link) |

## Self-driving

| State | Name on the page | What happens | Light |
|---|---|---|---|
| 0 | Ready | Off. Watches for a hand. | off |
| 1 | Hand seen | A hand was held closer than 8 cm for 2 s. Waits for it to go away (gives up after 10 s). | blue |
| 2 | Starting | Stands still. Three beeps, one second apart. | blue |
| 3 | Self-drive | Drives forward slowly (35 %). | green |
| 4 | Backing up | Something is closer than 30 cm: backs up for 0.6 s. | red |
| 5 | Turning | Turns on the spot until the way is clear past 50 cm. Tries the other way after 4 s. | red |

It stops by itself: after 3 minutes; when the sensor gives no usable reading for 0.6 s
(nothing at all, or nothing within 4 m, so a very large empty room ends a run); on
`X|0`; on any `M` or `W` command (driving by hand always takes over); when Follow line
is started. It will not
start below 6.8 V: the battery is checked once, at the end of the countdown. Started
from a phone, it also stops when no phone is in touch any more (see "Phone-started
self-driving" below). Started by hand, it runs on its own.

More detail:

- Speeds: 35 % forward, 30 % backing up, 45 % turning on the spot.
- The hand signal only counts after the view has been clear past 15 cm, and when no
  drive command has arrived for 2 s. So a wall cannot start it again and again, and
  it cannot start while somebody is driving.
- A start from a phone is accepted only if the car asked for a command within the
  last 0.25 s. The car ignores a start that arrives in its first 2 s after switch-on.
  So a start tapped while the car was off never runs later.

## Follow line

*Reviewed and tested on a computer. Not yet tried on the car.*

For a black line (tape) on a light floor. The sensor is Hiwonder's 4-probe line
follower on the sensor bus. From Hiwonder's lesson material it is device `0x78`, and
register 1 gives one byte with a bit for each probe, 1 = black. **That has not been
confirmed on this car.** The sensor test `L|2$` is how to confirm it
([005](005-safety-and-testing.md)). If the car steers away from the line, the sensor
is fitted the other way round: set `LINE_SIDE` to -1.

The car reads the sensor every 25 ms, and only while following or testing.

**Start** (`L|1`, or Follow line on the page). The car stands still for 3 seconds and
beeps three times, a second apart, while it checks the sensor. Then a high beep, and
it follows the line. It does not start if:

- the line sensor does not answer for 0.3 s ("Line sensor not found.");
- at the end of the 3 seconds no line is under the car, or all four probes are dark,
  as on a lifted car ("Line lost. Put the car on the line.");
- something has been closer than 20 cm in front and has not cleared past 30 cm;
- the battery is below 6.8 V at the end of the 3 seconds;
- it came from the module in the car's first 2 s after switch-on (as for `X|1`).

**Steering.** The car always drives "forward" (angle 90) and adds a turn.

| The probes see the line under | The car does |
|---|---|
| both middle probes | straight on at 28 % |
| one middle probe | 20 % with a gentle turn (14) toward that side |
| one outer probe only | turns on the spot (30) toward that side |
| nothing, just after it was on one side | turns on the spot toward the side it was last seen |
| nothing, and it was last in the middle | stands still |
| both outer probes and neither middle one | stands still |
| all four | straight on at 20 %, no turn, for at most 0.3 s |
| a failed sensor read | stands still for that moment |

No wheel is asked for more than 34 %. At a sharp corner (three probes on one side)
the car goes straight on and remembers that side, so it turns that way when the line
runs out from under it.

**It stops by itself:**

| When | Reason shown |
|---|---|
| No proper line for 1 s. Nothing, only the two outer probes, and all four dark all count as "no proper line". | Line lost |
| All four probes dark for 0.3 s without a break: an end mark, a lifted car, or a table edge. A crossing line passes if it takes less than 0.3 s. | End of the line |
| The line sensor is silent for 0.3 s, or 6 reads fail within one second. | Line sensor |
| Something closer than 20 cm in front: the wheels stop at once, turn included. They stay still until a reading past 30 cm. Not clear after 1 s: the run ends. | Something is in the way |
| The distance sensor gives no reading: the wheels stop at once. None for 0.6 s: the run ends. | The distance sensor sees nothing |
| After 3 minutes. | Three minutes are up |
| Started over the link, and the module does not answer for about a second. | The car lost the Wi-Fi link |
| `L\|0`, `X\|0`, any `M` or `W`, the red STOP, or self-driving starting. | none |

Started from a phone, it also stops when no phone has been in touch for 5 seconds
(see "Phone-started self-driving and Follow line" below). Started at the car (USB or
radio), it runs on its own, for 3 minutes at most.

More detail:

- **Something in front** is judged on the newest distance reading (one every 60 ms),
  whether the avoid brake is on or off. With the avoid brake **on**, the brake's own
  slower, averaged reading holds the wheels as well, turn included, and the Mode
  reading on the page shows "Braking" for as long as it holds.
- **"Nothing within 4 m" counts as clear** in Follow line, because a track often
  faces open floor. Only "no reading at all" counts as blind. Self-driving still
  treats both as blind.
- **The battery** is checked once, at the end of the 3 seconds.
- **Never both modes.** Starting one ends the other on the car.
- **Bus time.** A line read is never made in a pass of `loop()` that already had
  another transfer (the module's poll, the distance read, the report, a light
  change). One read takes about 0.4 ms, 6 ms at the very worst.

## The avoid brake

With the avoid brake on, the car will not drive forward when something is closer
than 20 cm, or when the sensor has given no reading at all for 0.3 s. It only ever
brakes: it never drives by itself. It does not help in the wheel test.

Two things to know. The avoid brake is **off** each time the car is switched on. And
it can come late: the 20 cm is judged on the average of the last three readings,
taken every 250 ms, so the brake can come up to about 0.75 s after the real distance
drops below 20 cm.

## The web side

The module runs **two** small web servers, each on its own task, so a slow download
on one phone can never hold up another phone's STOP.

| Port | Serves |
|---|---|
| 80 | `/` (the page) and `/photo.jpg` |
| 81 | every command and the status |

Both together use all 16 network connections the module allows.
**Do not add a third server or raise the connection counts.**

### Requests (port 81)

Every one answers with the status (below). `n` is a number that only goes up, one
series per phone. `h` is the STOP count the press began under.

| Request | Does |
|---|---|
| `/s` | Status only. The page asks twice a second. |
| `/d?a=&s=&r=&n=&h=` | Drive: angle, speed, turn. Speed and turn both 0 = stop. |
| `/w?i=&s=&n=&h=` | Wheel test: motor 0 to 3, speed. |
| `/stop?n=` | The red STOP. Ends self-driving and Follow line too. |
| `/x?on=1&n=&h=`, `/x?on=0` | Start, stop self-driving. |
| `/l?on=1&n=&h=`, `/l?on=0` | Start, stop Follow line. Same rules as `/x`. |
| `/a?on=` | Avoid brake. |
| `/c?on=&r=&g=&b=` | Sensor light. |
| `/g?o=` | Gripper. |
| `/b?b=` | Trim. |
| `/snap` | Take a photo. The page then fetches `/photo.jpg` from port 80. Only the phone that asked gets it, once. |

Speed and turn are cut to `MAX_SPEED` and `MAX_TURN` from `wifi_settings.h`, whatever
the phone asks for.

### The status answer

```json
{"mm":412,"mv":7650,"brake":0,"auto":0,"age":120,"link":1,"max":40,"maxturn":40,
 "avoid":1,"trim":8,"photo":0,"fails":0,"snap":0,"halt":1234,"deny":0,
 "line":0,"why":0,"lrun":3,"drv":0,"boot":48213977}
```

| Field | Meaning |
|---|---|
| `mm`, `mv` | distance (mm), battery (mV) |
| `brake` | 1 = the avoid brake is braking now |
| `auto` | self-driving state, 0 to 5 |
| `age` | how old the car's last reading is, in ms (-1 = none yet) |
| `link` | 1 = the car asked for a command within the last 0.7 s |
| `max`, `maxturn` | the speed and turn limits |
| `avoid`, `trim` | as the car reports them |
| `photo`, `fails`, `snap` | photos taken, photos failed, 1 = a photo is being taken |
| `halt` | the STOP count: goes up with every red STOP |
| `deny` | why this request was refused, or 0 |
| `line` | Follow line: 0 off, 1 following, 2 stopped: sensor not found, 3 stopped: line lost |
| `why` | why Follow line last stopped, 0 to 8 (see "The car says why") |
| `lrun` | Follow line runs seen since the module started. The page uses it to tell a new run from an old code. |
| `drv` | 1 = another phone is driving now |
| `boot` | a random number chosen each time the module starts. When it changes, the page says "The car's Wi-Fi restarted. Press again." |

The new fields are added at the end, so an older page still reads the answer. The
longest possible answer is 251 characters; the buffer holds 352.

### Why a request is refused (`deny`)

| Code | Meaning | The page says |
|---|---|---|
| 0 | accepted | |
| 1 | another phone is driving | "Another phone is driving." |
| 2 | STOP was pressed since this press began | "STOP was pressed. Let go, then press again." |
| 3 | the car is not answering | "The car is not answering." |
| 4 | arrived after a newer one from the same phone, or carries no number | held button: "Let go, then press again." A Start tap: nothing. |
| 5 | a broken request, or the phone's address could not be read | the same |

A refused press is dropped. Nothing starts later by itself.

## Who may make the car move

1. **Numbers.** Each phone numbers its commands. One that arrives after a newer one
   from the same phone is dropped, so a delayed "go" can never follow a stop.
2. **STOP latches.** Every red STOP raises the STOP count. A "go" carries the count
   from the moment the finger landed; if the count has moved on, the "go" is
   refused. So after any STOP, every phone must let go and press again. Starting
   self-driving and starting Follow line count as a "go" here.
3. **One driver.** While one phone has said "go" in the last 0.4 s, another phone's
   "go" and its ordinary button-release stops are ignored. The red STOP never is.
4. **Settings are open.** Any phone can change the avoid brake, light, gripper or
   trim, or take a photo, at any time, even while another phone is driving. The STOP
   count does not cover them.

These rules live in the module, so they cover phones. Commands that reach the car
another way (its USB cable or the Bluetooth radio: the Mac panel, `tools/carread.py`)
are not covered by them, nor by `MAX_SPEED`. Only the car's own watchdog and avoid
brake apply there.

### Phone-started self-driving and Follow line

A run started from a phone must not carry on with nobody able to stop it. So the car
marks such a run (flag bit 5), and the module tells the car to stop as soon as no
phone has asked for anything for **5 seconds** (page closed, phone locked or out of
range). After a module restart no phone has been seen, so it stops then too. The car
also stops such a run by itself if the module goes quiet for about a second.

Follow line started from a phone follows the same rule. The car has no flag bit left
to mark such a run, so it says so in its `Y` write. If no `Y` write has arrived for a
second (an older car program, or a lost write), the module applies the 5-second rule
to every Follow line run, to be on the safe side. A run started with `L|1$` on the
car's own USB cable is not stopped by the rule.

## The page

- A press counts after **90 ms** without the finger sliding more than 14 px, so a
  quick swipe to scroll does not drive (a slow one still can, see
  [005](005-safety-and-testing.md)). Sliding more than 28 px off a held button lets go.
- The Speed slider goes from 15 % to 40 % in steps of 5 and starts at 25 %.
- A held button repeats its command every **150 ms**.
- Only one request is in flight at a time. Order of urgency: STOP and "stop
  self-driving" (repeated until answered, up to 60 tries), then the held button,
  then release stops (sent three times), then one-off taps, settings, the photo,
  and last the status.
- A request that has no answer after 0.7 s is given up.
- Leaving the page, locking the phone or switching app lets go of everything.

New with the redesigned page (on the `follow-line` branch):

- **A STOP bar** is fixed to the bottom of the screen. The STOP in the middle of the
  arrows is still there. Both send `/stop`.
- **A state strip** at the top says what the car is doing in large words: Ready, You
  are driving, Self-driving, Following the line, Braking, Stopped, No car, and why a
  press was refused. It replaces the small status line; every message is still shown.
- **− and + buttons** sit beside the Speed slider and the Drive straight slider. The
  sliders are still there and work as before.
- **Landscape:** on a phone held sideways the arrows are on the left and the rest on
  the right.
- **Follow line** is one button between Start and Stop self-driving. Tap to start,
  tap again to stop. `/l?on=0` is urgent, like `/x?on=0`.
- **STOP goes first, always.** A `/stop` goes to the front of the urgent list with a
  fresh 60 tries, and cuts short whatever request is in flight. Once it is answered,
  a waiting `/x?on=0` or `/l?on=0` is dropped, because the module's `/stop` ends both.
- A gripper step cut short by a STOP is dropped. A light or trim change cut short by
  a STOP is sent once more, after the STOP.
- If the module answers a STOP but the car is not answering the module, the page says
  "STOP not confirmed: use the car's switch." instead of "Stopped.".
- A stop message is shown only for a run this page saw begin.
- Three labels changed. "Avoid brake" reads **Brake at walls**, "Gripper" reads
  **Claw**, "Turn left/right" reads **Spin left/right**. They send what they sent before.
- With a module that has no Follow line (no `line` in its status), the button says
  "This car has no Follow line yet." and sends nothing.

## Commands over USB to the module

115200 baud, one per line (`tools/talk.py` sends them):

| Command | Does |
|---|---|
| `PING` | answers `PONG` |
| `STATUS` | Wi-Fi, link and car state on one line (ends with `line=` and `why=`) |
| `MON 1`, `MON 0` | show, hide each reading the car sends (with `line=` and `why=`) |
| `CAR <command>` | hand one command to the car (`C`, `G`, `A`, `B`, `X\|1`, `X\|0`, `L\|1`, `L\|0` only; no `$`). The sensor test `L\|2` is typed on the car's own USB cable, not here. |
| `DRIVE <angle> <speed> <turn>` | one short push, same limits as the page. For bench tests: it ignores the STOP latch. |
| `LOOK L`, `R`, `U`, `D`, `C` | point the eyes |
| `PHOTO` | take a photo; answers `JPEG <bytes>` then the picture |

## The timings in one place

| What | Value | Where |
|---|---|---|
| Car asks the module | every 50 ms (500 ms when the module is missing) | `car_control.ino` |
| Car's I2C time limit | 3 ms per transfer | `car_control.ino` |
| Car sends readings | every 250 ms | `car_control.ino` |
| Watchdog | 500 ms | `WATCHDOG_MS` |
| Avoid brake distance | 200 mm | `BRAKE_MM` |
| Self-driving: near, clear | 300 mm, 500 mm | `AUTO_NEAR_MM`, `AUTO_CLEAR_MM` |
| Self-driving: longest run | 3 minutes | `AUTO_MAX_MS` |
| Self-driving: lowest battery | 6.8 V | `AUTO_LOW_MV` |
| Self-driving: ends with no usable reading for | 0.6 s | `autoUpdate()` |
| Hand signal: hand held for, then waits at most | 2 s, 10 s | `autoUpdate()` |
| Avoid brake: brakes with no reading for | 0.3 s | `zeroReads` |
| Car ignores a phone start after switch-on for | 2 s | `handle()`, case `X` |
| Follow line: sensor read | every 25 ms, only while following or testing | `LINE_READ_MS` |
| Follow line: stand-still check before it moves | 3 s, three beeps | `LINE_CHECK_MS` |
| Follow line: speeds | 28 % straight, 20 % steering or all dark, turn 14 gentle, 30 on the spot | `LINE_SPEED`, `LINE_SLOW`, `LINE_STEER`, `LINE_SPIN` |
| Follow line: no proper line for | 1 s | `LINE_LOST_MS` |
| Follow line: all four probes dark for | 0.3 s | `LINE_ALL_MS` |
| Follow line: line sensor silent for; failed reads in a second | 0.3 s; 6 | `LINE_SILENT_MS`, `LINE_FAIL_MAX` |
| Follow line: something in front, near and clear | 200 mm, 300 mm | `BRAKE_MM`, `AUTO_NEAR_MM` |
| Follow line: ends if still in front after | 1 s | `LINE_NEAR_END_MS` |
| Follow line: ends with no distance reading for | 0.6 s (10 reads) | `LINE_BLIND_READS` |
| Follow line: longest run; sensor test | 3 minutes; 60 s | `LINE_MAX_MS`, `LINE_WATCH_MS` |
| Follow line: a stop code and reason are kept for | 5 s | `lineUpdate()` |
| Car ignores a Follow line start from the module after switch-on for | 2 s | `handle()`, case `L` |
| The `Y` write: repeat; retry when refused | 250 ms; 25 ms | `lineTell()` |
| A `Y` write counts as fresh at the module for | 1 s | `onCarTells()` |
| "Go" freshness | 150 ms | `DRIVE_FRESH_MS` |
| "Start self-driving" freshness | 600 ms | `START_FRESH_MS` |
| "Start Follow line" freshness | 600 ms | `START_FRESH_MS` |
| Setting freshness | 1.5 s | `SETTING_FRESH_MS` |
| No phone watching | 5 s | `PHONE_GONE_MS` |
| One-driver window | 400 ms | `otherPhoneDriving()` |
| "The car is answering" window; window for a start | 0.7 s; 0.25 s | `linkAlive()`, `carJustAsked()` |
| A phone's command numbers are remembered for | 30 s | `inOrder()` |
| Page: repeat while held | 150 ms | `TICK` in `page.h` |
| Page: press counts after | 90 ms | `HOLD_MS` in `page.h` |
| Page: a request is given up after; STOP is retried | 0.7 s; up to 60 times | `call()`, `pump()` in `page.h` |

## Four things that bit us

1. **A time taken later than "now".** With unsigned numbers, `now - later` is not a
   small negative number, it is a huge positive one. It made self-driving skip its
   countdown. Rule: read the stored time first, then read the clock. On the car,
   the link poll must stay *above* `now = millis()` in `loop()`.
2. **Software serial and the servo.** Sending one radio byte switches interrupts off
   for almost a millisecond. If that covers the end of the servo's pulse, the pulse
   comes out too long and the gripper jerks. Radio bytes now wait in a queue and go
   out one per pass of `loop()`, only in the quiet part of the servo's cycle.
3. **The standard web server waits.** The Arduino `WebServer` class blocked for
   seconds on an idle phone connection. `esp_http_server` does not.
4. **The placeholder password removes the Wi-Fi code.** While the password is `CHANGE-ME`
   the compiler drops all the Wi-Fi code, so the program is half the size. Do not
   judge program size with the placeholder in place.
