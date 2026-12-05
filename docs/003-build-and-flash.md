# 003 Build and flash

How to load the programs onto the two boards. Commands are for a Mac; on Windows or
Linux only the port names differ.

> **Three rules, every time**
> 1. The car's **battery is off** during every upload.
> 2. If an upload fails, the board may hold half a program. **The car must not drive**
>    until an upload has finished and verified.
> 3. After new code: **wheels in the air first**, then the floor.

## What we used

| Tool | Version |
|---|---|
| arduino-cli | 1.5.1 |
| Arduino AVR Boards (for the Uno) | 1.8.8 |
| esp32 by Espressif (for the screen module) | 4.0.0 |
| Servo library | 1.3.0 |
| Python 3 with pyserial | for the helpers in `tools/` and the Mac control panel |

Other versions may work. The gripper fix in `car_control` depends on how Servo 1.3.0
uses its timer, so keep that one, or re-check the gripper if you change it.

## One-time set-up

Get the code, and work from inside its folder:

```bash
git clone https://github.com/wolfganggermain1/miniauto-wifi-drive.git
```

```bash
cd miniauto-wifi-drive
```

Then the build tools:

```bash
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

```bash
arduino-cli core update-index
```

```bash
arduino-cli core install arduino:avr@1.8.8 esp32:esp32@4.0.0
```

```bash
arduino-cli lib install Servo@1.3.0
```

For the helper scripts:

```bash
python3 -m venv .venv && .venv/bin/pip install pyserial
```

## Step 1. Back up the module's original firmware (once)

The screen module comes with Hiwonder's own program. Loading ours replaces it, so
save theirs first. Plug the module into the computer by its `usbmodem` socket
(see [002](002-hardware-and-wiring.md)) and find the port:

```bash
ls /dev/cu.usbmodem*
```

Read the whole 16 MB flash into a file (takes a few minutes). `esptool` comes with
the esp32 package; `pip install esptool` also gives it to you. (Older versions of
esptool spell the command `read_flash`.)

```bash
esptool --port /dev/cu.usbmodem101 read-flash 0 0x1000000 backup/original_full_flash.bin
```

```bash
shasum -a 256 backup/original_full_flash.bin
```

Keep that file safe. It is not in this repository (it is Hiwonder's) and git ignores
it. To go back to the original at any time, put your checksum into
`backup/restore_original.sh` (the line `EXPECTED_SHA=`) and run that script.

## Step 2. Choose your Wi-Fi password

```bash
cp robot_wifi/wifi_settings.example.h robot_wifi/wifi_settings.h
```

Open `robot_wifi/wifi_settings.h` and change `CHANGE-ME` to a password of your own,
8 to 63 characters. While it still says `CHANGE-ME` the Wi-Fi stays off.

Git ignores `wifi_settings.h`, so your password is never published. The same file
holds the speed limit (`MAX_SPEED`, 40 %) and how many phones may join (`MAX_PHONES`, 4).

## Step 3. Build

The car program:

```bash
arduino-cli compile -e --fqbn arduino:avr:uno car_control
```

The screen module program. The long name tells the tool about this board's memory:

```bash
arduino-cli compile -e --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc" robot_wifi
```

What to expect (5 December 2026): the car program is 17,426 bytes and uses 890 bytes
of memory; the module program is about 1.19 MB.

## Step 4. Load the car program (battery off)

Plug in the Uno's USB cable and find its port (ours is `/dev/cu.usbmodem11201`):

```bash
arduino-cli board list
```

```bash
arduino-cli upload -p /dev/cu.usbmodem11201 --fqbn arduino:avr:uno car_control
```

The car beeps once when its program starts.

### If the upload hangs

Ours did, for minutes. The Uno's USB port poured out about a megabyte of old data
each time it was opened, and the upload tool choked on it. What worked first time,
every time:

1. Open the port and read until it has been quiet for one second:

   ```bash
   .venv/bin/python tools/drain.py /dev/cu.usbmodem11201
   ```

2. Straight after it, run the upload tool yourself, with a 45-second limit so it can
   never hang for long:

   ```bash
   A=~/Library/Arduino15/packages/arduino/tools/avrdude/8.0.0-arduino1
   perl -e 'alarm 45; exec @ARGV' "$A/bin/avrdude" -C "$A/etc/avrdude.conf" -patmega328p -carduino -P/dev/cu.usbmodem11201 -b115200 -D "-Uflash:w:car_control/build/arduino.avr.uno/car_control.ino.hex:i"
   ```

   Success ends with a line saying the bytes of flash were **verified**. If it does
   not, do both steps again. The battery stays off until it does.

## Step 5. Load the screen module program (battery off)

Use the module's `usbmodem` socket (ours is `/dev/cu.usbmodem101`):

```bash
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc" robot_wifi
```

The module plays two rising beeps and shows the eyes. If the tool cannot connect,
you are in the wrong USB-C socket: move the cable to the other one.

## Step 6. Check the link without moving anything

Leave the **battery off** and both USB cables in. Both boards run, the motors have
no power. Ask the module what it sees:

```bash
.venv/bin/python tools/talk.py /dev/cu.usbmodem101 2 STATUS
```

A healthy answer looks like this (one line):

```
STATUS wifi=1 phones=0 i2c=1 car_asked=5231 last_ask_ms=12 sent=0 reports=1040 ...
```

- `wifi=1`: the Wi-Fi is on. (`0`: the password is still `CHANGE-ME` or shorter than
  8 characters, or the Wi-Fi or a web server failed to start.)
- `i2c=1`: the module is listening on the cable.
- `car_asked` goes up by about 20 a second: the car is asking for commands.
- `reports` goes up by about 4 a second: the car is sending its readings.

A full round trip, there and back: switch the avoid brake on through the module,
then read it back from the car.

```bash
.venv/bin/python tools/talk.py /dev/cu.usbmodem101 1 "CAR A|1"
```

```bash
.venv/bin/python tools/talk.py /dev/cu.usbmodem101 1 STATUS
```

The second answer should show `avoid=1`. `CAR A|0` switches it off again.

Do not judge the link through the Uno's own USB port: on ours it repeats old lines
for a while after it is opened. Check through the module, as above.

## Step 7. First drive

Go to [005 Safety and testing](005-safety-and-testing.md) and do the checks there,
wheels in the air first.

To drive: join the Wi-Fi `miniAuto` on a phone (the password is the one you chose;
tap the module's screen and it shows it), then open `http://192.168.4.1`.
The phone may say the Wi-Fi has no internet. That is right: stay connected.

## The other programs

Only one program lives on the screen module at a time. Loading any of these replaces
`robot_wifi` (and the phone page) until you load `robot_wifi` again. They build and
load the same way, with the same long `--fqbn`.

| Program | What it does |
|---|---|
| `robot_face` | The face only: eyes, touch, photo button. Wi-Fi never on. |
| `kids_demo` | Offline showcase: magic mirror, music paint, shout meter. Side button changes mode. |
| `link_probe` | Finds out what the module's cable carries. Commands are at the top of the file. |

## The Mac control panel (optional)

Before the phone page existed, the car was driven from a Mac over USB. It still works:

```bash
control_panel/start.sh
```

It opens `http://127.0.0.1:8765`. It needs the Uno's USB cable (car) and the
module's USB cable (eyes and photos).

`start.sh` takes no options. `server.py` has two, for use once `start.sh` has set
things up:

```bash
cd control_panel && .venv/bin/python server.py --phone
```

`--phone` lets a phone on the same Wi-Fi as the Mac use the panel; it prints a link
with a secret key. `--ble` reaches the car through `ble_bridge/` instead of the cable.

> **The Mac panel is not held to the phone page's limits.** Its speed slider goes to
> 100 %, and it talks straight to the car, so the module's speed cap and STOP rules
> do not apply to it. The car's own 0.5 s watchdog and avoid brake still do. Keep the
> slider low, and do not use the panel and the phone page at the same time.

Only one program can hold a board's USB port at a time. Close the panel before you
upload, and before you use `tools/talk.py`.

## The helper scripts

| Script | Use |
|---|---|
| `tools/talk.py PORT SECONDS [line ...]` | Sends lines to the screen module (115200 baud) and prints what comes back. |
| `tools/carread.py PORT SECONDS [command ...]` | Prints the car's reports (9600 baud); can send car commands, written without the `$`. Opening this port restarts the car. |
| `tools/drain.py PORT` | Empties the Uno's USB port before an upload that hangs. |
