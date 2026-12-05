# What was changed after round 1 of the review

Issue numbers refer to merged_finder_report.md / referee_report.md in this folder.
Files: robot_wifi/robot_wifi.ino ("ino"), robot_wifi/page.h ("page"), car_control/car_control.ino ("car").
The versions reviewed in round 1 are kept as robot_wifi.ino.bak-20261205-review1, page.h.bak-20261205-review1 and car_control.ino.bak-20261205-review1.

## Claimed FIXED

- **4 (CRITICAL, STOP not latched across phones).** ino, section "who may make the car move": each phone (by IP address, clientIp) has its own rising number (phones[] table, inOrder). The red STOP is a new endpoint `/stop` (onStop): it increments `haltGen`, stops the wheels, ends self-driving. Every "go" (`/d` with speed or turn, `/w` with speed, `/x?on=1`) must carry `h` = the STOP count the press began under; a "go" with an old `h` is refused (GO_STOPPED), so every phone has to let go and press again. One driver at a time: while one phone said "go" within the last 400 ms, another phone's "go" (GO_OTHER_PHONE) and its ordinary release-stops are ignored; `/stop` is never ignored. page: a press records `h = halt` at the moment it starts; on `deny` 2 or 1 the page drops the press locally (letGoLocally) and shows why; STOP calls `/stop`.
- **1 (stale one-off commands and settings).** ino: the 8-entry queue is gone. "start self-driving" is one flag with a 1.5 s age limit (autoOn / autoOnWaiting), settings are newest-wins slots with a 1.5 s age limit (setSlot / slotAt), "stop self-driving" is a counter of three sends that never expires and cancels a waiting start (autoOff). `/x?on=1` is refused with GO_NO_CAR when the car is not polling (linkAlive).
- **2 (stale answer after an aborted read).** ino onCarAsks: `i2c_ll_txfifo_rst(I2C_LL_GET_HW(1))` before every answer.
- **5 (stop self-driving sent once).** page: `urgent` list ('/stop', '/x?on=0'), repeated until a request succeeds (up to 60 tries), ahead of everything else in the pump.
- **6 (photo blocks the web server).** page: the photo is fetched inside the pump (getPhoto, blob URL), only when nothing else is waiting, and a button press cuts it short (kick aborts `idle`). ino: `send_wait_timeout = 2`, `recv_wait_timeout = 2`, `max_open_sockets = 10`; the photo is handed out once and then freed.
- **8 (bus hang recovery).** ino linkWatch: restart of the slave after 0.3 s without a poll (then every 0.5 s, three tries), not while a link callback is running.
- **17 (scroll swipe drives the car).** page: body `touch-action: pan-y`; only hold buttons have `touch-action:none`; a press counts after 90 ms without the finger moving more than 14 px (holdButton, HOLD_MS, SWIPE_PX); sliding more than 28 px off a held button lets go.
- **20 (pad jumps when text wraps).** page CSS: fixed-height header, a fixed one-line `#note` row above the readouts, fixed-height single-line readout cells, shorter mode names.
- **28 (avoid brake fails open).** car: `bool close = distanceMm < BRAKE_MM;` (0 = no reading now brakes when the avoid brake is on). The averaging lag is pre-existing and unchanged.
- **32 (half-received frame executed).** car poll block: `rxLink = ""` before feeding a read and again after it.
- **35 (self-driving ignores link loss) [pre-existing].** car: `autoByLink` is set when `X|1` arrives through the Wi-Fi module; while self-driving, `if (autoByLink && linkMiss >= 20) autoStop(700)`. Hand-started self-driving is unchanged.
- Lows also changed: 9 (read stored time before millis(): linkAlive, readingAge, linkWatch), 10 (inLinkCallback guard), 11 (USB CAR rejects '$' and non-printable characters), 12 (no queue to fill), 13 (photo handed out once), 15 (pump order), 16 (STOP also on click), 19 (trim slider disabled until known), 21 (gripper timers per button, cleared on STOP / blur / hidden), 22 (photoWanted cleared before the photo; page baseline = last known counts), 23 (readouts blanked on error / stale), 31 and 76 (link bytes no longer counted in the R diagnostic), 37 (now taken inside the lock), 38 (timed lock), 40 (a request with a missing or malformed number moves nothing), 41 (deny code returned to the page), 42 (single start flag), 46 (drive freshness 150 ms), 48 (press cuts a status fetch short), 50 (failed setting kept for retry), 51 (avoid button disabled until known), 53 (trim timer restarted), 54 (photo errors shown), 55 (speed read every tick), 57 (status wording), 58 (slide-off lets go), 59 (message when Start is tapped while holding), 62 (aria-pressed), 63 (Stop self-driving has a red border), 69 (no status polling while the tab is hidden), 71 (autoStart zeroes carSpeed, carRot, testMotor), 90 (more sockets).

## Deliberately NOT changed (owner's decision or out of scope)

- 34: the hand gesture that starts self-driving is the owner's feature; unchanged.
- 3: a command is still removed when the car asks for it (no acknowledgement). Stops are sent three times; a lost setting is re-sent by the user.
- 7: a "go" delayed by the network is dropped if any later request from that phone was handled first (per-phone numbers); the window is now 30 s.
- 27 (no checksum), 30 (no priority between USB, radio and Wi-Fi), 52 (light and gripper state are not read back), 61 (zoom stays disabled so a double tap cannot zoom while driving), 64, 65, 66, 89.
- Pre-existing in the car or face firmware and left alone: 33, 43, 72, 73, 79, 80 (frozen PWM area), 82, 83, 84, 87.
- Frozen by the owner and untouched: mecanum mixing, trim logic, PWM_Out guard, Wire.setWireTimeout(3000, true).
