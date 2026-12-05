# Building on this project

You are welcome to. These are the rules the project settled on while it was being
built. They are short, and each one is here because of something that went wrong or
nearly did.

## The rules

1. **Children are around the car. Keep speeds low.** `MAX_SPEED` and the self-driving
   speed stay low unless there is a very good reason.
2. **Never remove a feature.** Every change adds on top. If something has to go, ask
   the owner first. (The phone page did not replace the Mac panel, the face or the
   hand signal: they all still work.)
3. **Back up before you edit.** Copy the file beside itself first:
   `name.bak-YYYYMMDD-tag`, for example `car_control.ino.bak-20261205-clawfix`.
   Git ignores these copies. Commit as well, but keep the habit: the copy is right
   there when the car is on the desk and something has just broken.
4. **Review before it goes on the car.** Any change to `car_control/`, `robot_wifi.ino`
   or `page.h` is reviewed first. [docs/008](docs/008-review-record.md) shows how.
   (The rule came in with the full phone build. It now covers everything.)
5. **Battery off for every upload.** If an upload fails, the board may hold half a
   program: no driving until an upload has verified.
6. **Wheels in the air first, then the floor.** The checks are in
   [docs/005](docs/005-safety-and-testing.md).
7. **One program holds a USB port at a time.** Close the Mac panel and any serial
   monitor before you upload. If two people (or two AI sessions) work on the car,
   agree who has the cable.
8. **Never publish the Wi-Fi password.** It lives in `robot_wifi/wifi_settings.h`,
   which git ignores. Do not copy it into code, documents or pictures.
9. **Write down what you checked and what you did not.** "Should work" is not a
   result. The table in docs/005 is the place.

## Do not change these without a new review and a new round of tests

They look ordinary. Each one was tuned or fixed on the real car.

| In `car_control.ino` | Why it is fixed |
|---|---|
| `Velocity_Controller` (the wheel mixing) and the trim | It drives straight on this car. |
| `PWM_Out`: a wheel at 0 is held fully off | Without it a stopped car could twitch or creep. |
| `Wire.setWireTimeout(3000, true)` | A stuck sensor cable must not freeze the car. |
| The link poll sits above `now = millis()` in `loop()` | Below it, self-driving skipped its countdown. |
| `servoGap()` and `radioPump()` | They stop the gripper twitching. They depend on Servo library 1.3.0. |
| The 18-byte answer and the 50 ms poll | The read must finish inside the 3 ms limit. |

| In `robot_wifi.ino` and `page.h` | Why it is fixed |
|---|---|
| Two web servers, 3 + 7 connections | That uses all 16 the module has. One more and something fails. |
| Nothing is queued for the car | A queue is how an old command moves a car that should be still. |
| `/stop` always raises the STOP count | When in doubt the car stays stopped. |
| A stored time is read before `millis()` | The other order wraps to a huge number. |

## How a change usually goes

1. Say what you want in one sentence, and how you will know it works.
2. Read the part of [docs/004](docs/004-how-it-works.md) that it touches.
3. Back up the files. Make the smallest change that does it.
4. Build both programs ([docs/003](docs/003-build-and-flash.md)).
5. Have it reviewed. Fix what is real. Repeat until it passes.
6. Battery off: upload. Bench check. Wheels in the air. Floor.
7. Update the documents: the command tables in docs/004, the checks in docs/005,
   the roadmap in docs/007.

## Working with an AI assistant

Most of this project was written by Claude, with a person at the car doing every
test. That worked because of the rules above, and because of three habits:

- The person describes what the car **did**, in plain words. The assistant does not
  guess what happened.
- The assistant keeps its instructions short during hands-on work: one step, then wait.
- Since the full phone build: nothing the assistant writes goes onto the car until a
  separate review has passed it.

[CLAUDE.md](CLAUDE.md) gives an assistant these rules at the start of every session.

## Style

- Plain words in comments and documents. Somebody new to the project should
  understand a comment without looking anything up.
- Match the code around your change. Do not tidy code you were not asked to touch.
- Documents in `docs/` are numbered: `001-`, `002-`, and so on.
