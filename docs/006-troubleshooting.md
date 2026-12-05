# 006 Troubleshooting

Find what you see on the left. Most of these happened to us. The rest follow from how
the code works.

## Driving

| What you see | Why | What to do |
|---|---|---|
| The car just spins, or goes sideways when it should go forward. | Motor plugs are in the wrong sockets. | Wheels in the air. Use the wheel test under Set-up and put each plug where [002](002-hardware-and-wiring.md) says. |
| Forward is back and back is forward. Turning looks fine. | Left and right motors are swapped (easy to do with the car upside down). | Swap M1 with M3, and M2 with M4. |
| It curves when it should go straight. | The two sides are not equally strong. | Set-up, "Drive straight": curves left, slide right; curves right, slide left. The car remembers it. Our car needs 8. |
| A press does nothing; the page says "Hold the button to drive." | The tap was shorter than 90 ms. (If the finger slides, the press is dropped with no message.) | Press and hold still. |
| "Let go, then press again." keeps coming back. | The page is open in two tabs on this phone; the older tab is refused. | Close the older tab. |
| "Connecting to the car…" | The button was pressed before the page had its first answer from the car. | Wait for "Car connected", then press. |
| "Trying to stop the car…", then "Could not reach the car. Use the switch on the car." | A STOP could not be delivered: the phone has lost the module. The page tries 60 times, then gives up. | Use the switch on the car. Hand driving has already stopped by itself; self-driving started by hand has not. |
| "STOP was pressed. Let go, then press again." | Somebody pressed the red STOP, on any phone. | Let go and press again. |
| "Another phone is driving." | Only one phone drives at a time. | Wait until the other finger is lifted. |
| The car stops although the button is held. | The Wi-Fi dropped a few commands and the watchdog stepped in, or the avoid brake is on and something is close. | Move closer to the car. Look at Mode: "Braking" means the avoid brake. |

## Self-driving

| What you see | Why | What to do |
|---|---|---|
| Three beeps, then a low beep, and it does not move. | The battery is below 6.8 V. | Charge the battery. |
| "Battery too low for self-driving (needs 6.8 V)." | The same, caught by the page. | Charge the battery. |
| It stops by itself about 5 seconds after starting. | It was started from a phone, and no phone is in touch any more (page closed, phone locked). | Keep the page open, or start it by hand at the car. |
| It starts when nobody asked. | Something stayed closer than 8 cm to the sensor for 2 seconds, then moved away. That is the hand signal. | Keep things away from the sensor while the car is on. Press STOP or use the switch. |
| "Let go of the drive button first." | Start self-driving was tapped while a drive button was held. | Let go, then tap Start. |
| It stops after a few minutes. | Runs end after 3 minutes, on purpose. | Start it again. |
| It stops with a low beep in the middle of a run. | The sensor gave no usable reading for 0.6 s: nothing at all, or nothing within 4 m. | Check the sensor's cable. In a very large empty room this is expected. |

## The gripper

| What you see | Why | What to do |
|---|---|---|
| The gripper does nothing. | The plug is in the wrong place. | It goes on the 3-pin header marked `- 5V S`, brown wire to `-`. Not in a 4-pin sensor port. Pictures in [002](002-hardware-and-wiring.md). |
| The plug does not fit the white socket marked `S + -`. | That socket is smaller than a servo plug. | Use the `- 5V S` header. |
| The gripper gives a small jerk again and again, but not when fully open. | An old car program: sending to the radio stretched the servo's pulse. | Load the current `car_control`. The story is in [008](008-review-record.md). |

## Wi-Fi and the page

| What you see | Why | What to do |
|---|---|---|
| There is no Wi-Fi called miniAuto. Tapping the screen shows "Wi-Fi is off". | The password is still `CHANGE-ME`, or shorter than 8 characters. | Set it in `robot_wifi/wifi_settings.h` and load `robot_wifi` again. |
| The network disappears while the phone is joining. | Seen once, on the first try. The module had not restarted. | Try again. It joined the second time. |
| I forgot the password. | | Tap the module's screen: it shows the name, the password and the address for 10 seconds. |
| The phone says the Wi-Fi has no internet and wants to leave. | True, it has none. | Choose to stay connected. On some phones, switch mobile data off while driving. |
| The page says "No readings from the car" or "Connected, waiting for readings". | The car is asking for commands, but its readings are old or have not arrived yet. | Wait a few seconds. If it stays, switch the car off and on. |
| The page says "The car is not answering". | The module is fine but the car is not asking it for commands: car off, cable loose, or no `car_control` on the Uno. | Switch the car on. Check the 5-pin cable. |
| The page says "No connection to the car". | The phone has lost the module. | Check the phone is still on the car's Wi-Fi, and that the page was opened as `http://192.168.4.1`. Move closer. |

## Photos

| What you see | Why | What to do |
|---|---|---|
| "Say cheese…" | The photo is being taken. The screen flashes white and shows the photo for a moment. | Wait a few seconds. |
| "The camera could not take a photo. Try again." | The camera did not start or gave no picture. | Try again. |
| "The photo did not arrive. Take another." | The download was cut short, often by a button press. | Take another. |
| "No photo came back. Try again." | Nothing arrived within 12 seconds. | Try again. |

## Loading programs

| What you see | Why | What to do |
|---|---|---|
| The tool cannot connect to the screen module. | The cable is in the module's other USB-C socket. | Move it to the other hole. The right one shows up as `usbmodem`, the wrong one as `usbserial`. Turning the plug over does not help. |
| The upload to the Uno hangs for minutes. | The Uno's USB port pours out old data when opened and the tool chokes. | Stop it. Follow "If the upload hangs" in [003](003-build-and-flash.md). |
| "programmer is not responding", or the check after upload fails. | The same cause. | The same fix. The battery stays off until an upload verifies. |
| The module program is suddenly half the size. | The password is `CHANGE-ME`, so the compiler left all the Wi-Fi code out. | Nothing is wrong. Put a real password in. |
| Readings through the Uno's USB look frozen or repeat. | That port repeats old lines for seconds after it is opened. Opening it also restarts the car (one beep). | Ignore the first 4 seconds, or check through the module with `STATUS`. |

## Beeps

| Beep | Meaning |
|---|---|
| One beep from the car at switch-on | The car program has started. |
| Two rising beeps from the module | The module program has started. |
| Two quick beeps from the module | The screen was tapped. |
| One high beep from the car | It has seen the hand signal and is waiting for the hand to go away. |
| Three beeps, a second apart | Self-driving countdown. Then a higher beep: it moves. |
| A short mid beep while driving forward | The avoid brake has just stopped the car. |
| A low beep | Self-driving refused to start, or lost the sensor. |
| A beep a little higher than that, at the end of a run | The 3 minutes are up, or the module went quiet during a phone-started run. |
| A falling pair from the module, with a white flash | A photo is being taken. |

## Bluetooth

| What you see | Why | What to do |
|---|---|---|
| The phone gets the car's reports over Bluetooth, but no command ever reaches the car. | On our unit the radio's output to the car is dead: not one byte arrives, on its own header or on a jumper to D2. Software cannot fix that. | Use the Wi-Fi build. To test another radio: the car prints an `R` line each second it receives any bytes. |

## Going back to the original

To put Hiwonder's own program back on the screen module, run
`backup/restore_original.sh` with the backup you made in [003, step 1](003-build-and-flash.md).
