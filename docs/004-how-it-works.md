# 004 How it works

Read this before you change the code. It lists every message that passes between the
phone, the screen module and the car, and the timing each one relies on.

## The three parts

| Part | Program | Job |
|---|---|---|
| Phone | `robot_wifi/page.h` (a web page) | Buttons. Sends what the finger is doing, shows the readings. |
| Screen module (ESP32-S3) | `robot_wifi/robot_wifi.ino` | Wi-Fi, two small web servers, decides who may drive, hands the car **one** command each time it asks. Also the face, touch and camera. |
| Car (Arduino Uno) | `car_control/car_control.ino` | Motors, sensor, buzzer, gripper, self-driving, and the last word on safety: the watchdog. |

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
3. a "go", if it is less than **150 ms** old (older: thrown away)
4. "start self-driving" (`X|1`), if less than **600 ms** old
5. a setting (avoid brake, light, gripper, trim, or one typed over USB), if less than
   **1.5 s** old

Stops never expire. Everything else has an age limit, and each kind keeps only its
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

## Car commands

The same commands work from the USB cable (9600 baud), the Bluetooth radio and the
module. Each ends with `$`.

| Command | Does |
|---|---|
| `M\|angle\|speed\|turn$` | Drive. Angle 0 to 359 (90 = forward, 0 = right). Speed 0 to 100. Turn -100 to 100 (+ = left). Ends self-driving and the wheel test. |
| `W\|motor\|speed$` | Wheel test: spin one motor (0 to 3) alone, speed -100 to 100. |
| `X\|1$`, `X\|0$` | Self-driving on (with the countdown), off. |
| `A\|1$`, `A\|0$` | Avoid brake on, off. |
| `C\|r\|g\|b$` | Colour of the sensor's lights. `0\|0\|0` = off. |
| `G\|offset$` | Gripper angle, -90 to 90 from the middle. |
| `B\|n$` | Straight-line trim, -30 to 30. `+` slows the right wheels, `-` the left. Kept when the power is off. |

`M` and `W` feed the **watchdog**: if neither arrives for **500 ms**, the wheels stop.

What the car prints on USB and radio:

| Line | When |
|---|---|
| `CAR BOOT`, `CAR READY` | at start |
| `T <mm> <mV> <braking 0/1>` | every 250 ms |
| `S <state>` | each time the self-driving state changes |
| `B <n>` | at start, and when the trim is changed |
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
`X|0`; on any `M` or `W` command (driving by hand always takes over). It will not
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
| `/stop?n=` | The red STOP. |
| `/x?on=1&n=&h=`, `/x?on=0` | Start, stop self-driving. |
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
 "avoid":1,"trim":8,"photo":0,"fails":0,"snap":0,"halt":1234,"deny":0}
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
   refused. So after any STOP, every phone must let go and press again.
3. **One driver.** While one phone has said "go" in the last 0.4 s, another phone's
   "go" and its ordinary button-release stops are ignored. The red STOP never is.
4. **Settings are open.** Any phone can change the avoid brake, light, gripper or
   trim, or take a photo, at any time, even while another phone is driving. The STOP
   count does not cover them.

These rules live in the module, so they cover phones. Commands that reach the car
another way (its USB cable or the Bluetooth radio: the Mac panel, `tools/carread.py`)
are not covered by them, nor by `MAX_SPEED`. Only the car's own watchdog and avoid
brake apply there.

### Phone-started self-driving

A run started from a phone must not carry on with nobody able to stop it. So the car
marks such a run (flag bit 5), and the module tells the car to stop as soon as no
phone has asked for anything for **5 seconds** (page closed, phone locked or out of
range). After a module restart no phone has been seen, so it stops then too. The car
also stops such a run by itself if the module goes quiet for about a second.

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

## Commands over USB to the module

115200 baud, one per line (`tools/talk.py` sends them):

| Command | Does |
|---|---|
| `PING` | answers `PONG` |
| `STATUS` | Wi-Fi, link and car state on one line |
| `MON 1`, `MON 0` | show, hide each reading the car sends |
| `CAR <command>` | hand one command to the car (`C`, `G`, `A`, `B`, `X\|1`, `X\|0` only; no `$`) |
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
| "Go" freshness | 150 ms | `DRIVE_FRESH_MS` |
| "Start self-driving" freshness | 600 ms | `START_FRESH_MS` |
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
