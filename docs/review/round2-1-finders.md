# Round 2: merged Finder report (2 finders), numbered R1-R35

The code under review in this round is the frozen copy in
(review folder)/snapshot_r2/
  robot_wifi/robot_wifi.ino ("ino"), robot_wifi/page.h ("page"), robot_wifi/wifi_settings.h, car_control/car_control.ino ("car"), car_control/Ultrasound.cpp, Ultrasound.h
All line numbers refer to that copy. Full finder wording: round2_finder_E_esp32_page.md and round2_finder_F_car_i2c.md in the review folder. Background: round1_fix_log.md, referee_report.md.
Points: MEDIUM 5, LOW 1 (no finder claimed a CRITICAL).

## Claimed MEDIUM
R1. [E-M1] A press that started before STOP can count after it. page 345, 328, 382-387: the STOP count `h` is read when the 90 ms wait ends (start()), not when the finger lands; stopAll does not cancel a waiting press. Finger lands on an arrow, STOP is hit within 90 ms, the /stop reply updates `halt`, the wait ends with the new count and the car drives without the finger being lifted.
R2. [E-M2] `clientIp` returning 0 (getpeername fails on a reset connection) lets a "go" through: ino 575, 606, 616: fresh phones[] row (late-go check skipped), `driverIp = 0` (= no driver), and a release-stop from the driving phone with ip 0 is ignored. A late "go" can drive ~650 ms after release.
R3. [F-M1] Queued Start requests restart self-driving after the user drove to cancel it. page 433-437, 325-338: up to 6 `/x?on=1` can queue; holding an arrow ends self-driving on the car but does not empty the queue; on release a remaining X|1 goes out and the car beeps and drives off by itself.
R4. [F-PARTLY35] Phone-started self-driving is not tied to the phone. car 246, ino 912-924: after an ESP32 reset the slave answers again in under 1 s, so `linkMiss` never reaches 20; and when the phone leaves or locks, the module keeps answering. Up to 3 minutes of self-driving no phone can stop.
R5. [E-6 partly] One server task still sends the 24.6 KB page and the photo; `send_wait_timeout = 2` is per send() call, so a phone on weak Wi-Fi can hold up another phone's STOP for several seconds (the wheels stop by watchdog; self-driving does not). ino 648, 772, 809.
R6. [E-8, F-8 partly] linkWatch only runs from loop() (ino 936), which is blocked about 4 s while a photo is taken (takePhoto, delay(2500) at ino 310) and during beeps: the 0.3 s bus recovery is not met then.
R7. [E-10 partly] `inLinkCallback` is not atomic with `Wire1.end()` (ino 527-531): a callback can start right after the check; end() then deletes the task and frees txBuffer while it runs; if the task dies with the flag set, linkWatch never restarts the slave again.
R8. [E-12 partly] The access point still allows only 2 stations (ino 800): two pupils' phones lock the teacher's phone out of the STOP.
R9. [E-41 partly] Deny codes 4 (late) and 5 (malformed) are returned but the page ignores them (page 226-229): the button lights and nothing happens.
R10. [E-48 partly] `kick()` cuts the status fetch short, but the loop then sleeps the default 60 ms (page 294, 321): the first "go" is still ~60 ms late.
R11. [E-L4, F-L5] `/x?on=1` does not check `otherPhoneDriving` (ino 703-719): a second phone can start self-driving while the first is driving (the driver's car stutters; no refusal shown).

## Claimed LOW
R12. [E-L1] A press before the first status reply sends `h=0` and is refused with the wrong message "STOP was pressed" (page 165, 315, 226).
R13. [E-L2] A `/stop` retry the page gave up on still raises `haltGen` when it arrives late (ino 694-695).
R14. [E-L3] The STOP retries give up silently after ~49 s; the comment at page 161 ("until the car has taken it") is wrong.
R15. [E-L5] Any refusal code 2 on any reply (e.g. to a start request) drops the press currently held (page 226).
R16. [E-L6] The 400 ms driver window leaks when Wi-Fi is slow (ino 606).
R17. [E-L7] With two phones waiting for photos, one fetches the other's; the other gets a 404 (page 241, ino 773-777).
R18. [E-L8] A press that cuts a photo download short after the ESP32 finished sending loses the photo (page 183, ino 773).
R19. [E-L9] `letGoAll` does not cancel a press still inside its 90 ms wait (page 461, 345).
R20. [E-L10, F-L8] USB `CAR`: anything starting with X other than exactly `X|0` starts self-driving (ino 885-886).
R21. [E-L11] `haltGen` restarts at 1 when the ESP32 reboots (ino 568).
R22. [E-L12] USB `STATUS` prints `stops=haltGen` = 1 before any STOP (ino 869, 872).
R23. [E-L13] The local `char phones[28]` hides the global `phones[]` table (ino 840).
R24. [E-L14] STOP leaves a waiting gripper move (`want.g`) which is still sent (page 382-387).
R25. [E-L15] A tap shorter than 90 ms does nothing and shows nothing (page 345).
R26. [E-L16] The battery note blanks and comes back every 3 s (page 229).
R27. [E-L17] Two tabs on one phone: the older tab is refused as late, silently (page 166, ino 599).
R28. [E-L18] USB `DRIVE` ignores the STOP latch (ino 893).
R29. [E-L19] A swipe that starts on the pad cannot scroll the page; a slow swipe (under 14 px in 90 ms) drives until the finger is 28 px off the button.
R30. [F-L1] `updateEyes` takes `now` before reading `lastCommand`, which the web server task can update: wrap; eyes wander instead of following. Cosmetic (ino 337, 344 vs 659).
R31. [F-L2] Avoid brake with the averaging filter: "nothing in range" (-1) mixed with a failed read (0) averages to 0 and now brakes and beeps; [-1, -1, 500] averages to 166 and brakes (the latter also before the change) (Ultrasound.cpp 103-111; car 435, 475).
R32. [F-L3] Confusing beeps when the link is lost during the countdown (car 228-246).
R33. [F-L4] A trim set while the Uno is not answering is dropped silently after 1.5 s; the slider keeps showing the unapplied value (ino 449-453, 750-757; page 196-199).
R34. [F-L6] The red STOP hands over only one wheel stop; X|0 does nothing to manual driving; if that one handover is aborted the wheels run up to 500 ms (ino 697; car 183-184, 349).
R35. [F-L7] Quick power cycle: the link looks alive for 700 ms after the car is switched off, X|1 is stored 1.5 s; switched back on inside that window the countdown starts (ino 509, 446).
