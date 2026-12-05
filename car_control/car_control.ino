/*
 * Safe remote control for the Hiwonder miniAuto (Arduino Uno + mecanum wheels).
 * Based on Hiwonder's app_control.ino motor maths, with safety changes:
 *   1. The car only moves while commands keep arriving. If nothing arrives
 *      for 500 ms (button released, cable pulled, page closed) it stops.
 *   2. "Avoid" is a brake: with it on, the car refuses to drive forward
 *      when something is closer than 20 cm (it never drives by itself).
 *   3. Fixed the uninitialised loop counter in Motors_Set().
 *   4. A wheel set to 0 is held fully off (the timer used to let short
 *      pulses through, so a "stopped" car could twitch or creep).
 *
 * Commands (9600 baud, each ends with '$'):
 *   M|angle|speed|rot$  drive: angle 0..359 (90 = forward, 0 = right),
 *                       speed 0..100, rot -100..100 (+ = turn left)
 *   C|r|g|b$            ultrasonic LED colour (0|0|0 = off)
 *   G|offset$           claw angle offset -90..90 (0 = reset)
 *   A|1$ / A|0$         avoid brake on / off
 *   W|i|speed$          wheel test: spin motor i (0..3) alone
 *   B|n$                straight-line trim -30..30: + slows the right wheels,
 *                       - slows the left (kept in EEPROM; reported as "B n")
 *   X|1$ / X|0$         self-driving on / off (see below)
 * Every 250 ms it reports:  T <distance mm> <battery mV> <braking 0/1>
 * On each self-driving change it reports:  S <state 0..5>
 * Bluetooth (5 Dec 2026): the radio's own header (pins 0/1) never delivered a
 * byte to the Uno, so the radio is wired by jumpers to D2 (radio TX, car
 * listens) and D4 (radio RX, car talks), software serial 9600. Commands are
 * accepted from the USB cable and the radio alike; every report goes to both.
 *
 * Once a second, if anything arrived, it reports what the serial line heard:
 *   R <bytes in the last second> <last bytes received, in hex>
 *   (added to check whether the Bluetooth radio's data arrives clean)
 *
 * Self-driving mode (added 5 Dec 2026, WG asked for a car that runs by itself):
 *   Start: hold a hand 2-8 cm in front of the sensor for 2 s (one high beep),
 *   then take the hand away: three beeps, then it drives. X|1$ also starts it.
 *   It drives slowly forward (green light). Something closer than 30 cm: it
 *   stops, backs up a little and turns on the spot (red light) until the way
 *   is clear past 50 cm, then drives on.
 *   It stops by itself after 3 minutes, after a bad sensor reading lasting
 *   0.6 s, on X|0$, or on any M or W command. It will not start below 6.8 V.
 *   The power switch always stops it.
 *
 * Wi-Fi module (added 5 Dec 2026): the ESP32 AI module, on its own cable, is an
 *   I2C device at address 0x55 on the sensor bus (its cable carries nothing else).
 *   Every 50 ms the car asks it for a waiting command and reads 18 bytes; bytes
 *   above 0x7F are padding, the rest are ordinary commands ("$M|90|30|0$").
 *   With each T report the car also writes the readings to the module as 7 bytes:
 *   'T', distance mm (low, high), battery mV (low, high), flags (bit 0 = braking,
 *   bits 1-3 = self-driving state, bit 4 = avoid brake on, bit 5 = self-driving was
 *   started from the phone), straight-line trim.
 *   If the module does not answer 20 times in a row the car asks only twice a
 *   second, so a missing module costs nothing.
 *   The 500 ms watchdog still applies: no fresh command, no movement.
 *   After the skool review of 5 Dec 2026: only a complete command from one read is
 *   run (a half-received one is thrown away); self-driving that was started from the
 *   phone stops if the module stops answering for a second, and the module tells it
 *   to stop when no phone is watching any more (started by hand it runs as before);
 *   starting self-driving first stops the wheels; and with the avoid brake on, a
 *   sensor that gives no reading at all for 0.3 s now brakes instead of letting the car go.
 */
#include <Arduino.h>
#include <Servo.h>
#include <Wire.h>
#include <EEPROM.h>
#include <SoftwareSerial.h>

SoftwareSerial radio(2, 4);  // RX = D2 (from radio TX), TX = D4 (to radio RX)

// Bytes waiting to go out on the radio. They are sent one per pass of loop() by
// radioPump() (further down), not straight away: see the note there.
uint8_t radioQ[128];  // room for the largest burst of lines one pass can print (about 66 bytes) twice over
uint8_t radioHead = 0, radioCount = 0;

// Writes every report to the USB serial and to the radio.
class BothOut : public Print {
 public:
  size_t write(uint8_t c) override {
    Serial.write(c);
    if (radioCount < sizeof(radioQ)) {  // if the queue is ever full the radio copy loses this byte; USB still has it
      radioQ[(uint8_t)(radioHead + radioCount) % sizeof(radioQ)] = c;
      radioCount++;
    }
    return 1;
  }
};
BothOut out;
#include "Ultrasound.h"

const uint8_t buzzerPin = 3;
const uint8_t servoPin = 5;
const uint8_t motorpwmPin[4] = {10, 9, 6, 11};
const uint8_t motordirectionPin[4] = {12, 8, 7, 13};
const uint32_t WATCHDOG_MS = 500;
const uint16_t BRAKE_MM = 200;
const int pwmFrequency = 500;
const int period = 10000000 / pwmFrequency;

Servo claw;

// The radio sends each byte with interrupts switched off for about 0.94 ms (software serial).
// Two things went wrong with sending a whole report in one go (found on the car, 5 Dec 2026):
// 1. If a byte covered the moment the gripper servo's pulse should end, the pulse came out
//    up to 1 ms too long and the gripper jerked towards "open" with every report (no jerk at
//    the fully open end, a jerk everywhere else).
// 2. A report of 15 bytes held loop() for about 16 ms, and the wheels' power pulses are made
//    in loop().
// So radio bytes now wait in radioQ and loop() sends one per pass, and only in the quiet
// part of the servo's 20 ms cycle. The Servo library runs that cycle on Timer1: TCNT1 counts
// 0..40000 in half-microsecond steps, the pulse starts at 0 and has ended by 4800. A byte
// may start from 5000 on. Near the top (up to 39800) a byte that runs over the end of the
// cycle only makes the next pulse start a little late; its length stays right.
bool servoGap() {
  if (!claw.attached()) return true;
  uint8_t sreg = SREG;
  cli();
  uint16_t t = TCNT1;  // a clean two-byte read
  SREG = sreg;
  return t >= 5000 && t <= 39800;
}

void radioPump() {
  if (!radioCount || !servoGap()) return;
  radio.write(radioQ[radioHead]);
  radioHead = (radioHead + 1) % sizeof(radioQ);
  radioCount--;
}

Ultrasound ultrasound;
int carAngle = 0;
uint8_t carSpeed = 0;
int8_t carRot = 0;
int8_t testMotor = -1;   // wheel test: which motor, -1 = off
int8_t testSpeed = 0;
bool avoidOn = false;
bool braking = false;
uint16_t distanceMm = 0;
uint32_t lastCommandMs = 0, lastReportMs = 0;
uint32_t previousTime_us = 0;
String rx;
String rxRadio;  // the radio has its own command buffer
String rxLink;   // and so has the Wi-Fi module
const uint8_t LINK_ADDR = 0x55, LINK_LEN = 18;
uint32_t lastLinkMs = 0;
uint8_t linkMiss = 0;      // times in a row the Wi-Fi module did not answer
bool fromLink = false;     // true while a command from the Wi-Fi module is being handled
uint8_t zeroReads = 0;     // sensor reads in a row that gave nothing (0): 5 = no reading for 0.3 s
bool autoByLink = false;   // self-driving was started from the phone (through the Wi-Fi module)
uint16_t rxCount = 0;      // bytes received since the last R report
uint8_t rxLast[12];        // the most recent bytes received, oldest first
uint8_t rxLastN = 0;
uint32_t lastRxReportMs = 0;

void PWM_Out(uint8_t pin, int8_t duty) {
  if (duty <= 0) { digitalWrite(pin, LOW); return; }  // stopped wheel: never a stray pulse
  uint32_t now = micros();
  int highTime = (period / 100) * duty;
  digitalWrite(pin, (now - previousTime_us) <= (uint32_t)highTime ? HIGH : LOW);
  if (now - previousTime_us >= (uint32_t)period) previousTime_us = now;
}

void Motors_Set(int8_t m0, int8_t m1, int8_t m2, int8_t m3) {
  int8_t motors[4] = {m0, m1, m2, m3};
  bool direction[4] = {1, 0, 0, 1};
  for (uint8_t i = 0; i < 4; ++i) {  // i now starts at 0
    if (motors[i] < 0) direction[i] = !direction[i];
    digitalWrite(motordirectionPin[i], direction[i]);
    PWM_Out(motorpwmPin[i], abs(motors[i]));
  }
}

// Wheel test, 5 Dec 2026: which motor drives which wheel on this car, and
// +1 if a positive W command rolls that wheel forward (-1 if backward).
const uint8_t FL = 0, BL = 1, FR = 2, BR = 3;
const int8_t wheelSign[4] = {1, 1, 1, 1};  // motor 0..3
int8_t balance = 8;  // first drive curved left (right side stronger), so start by slowing the right a little
const uint8_t EE_BALANCE = 0, EE_MARK = 1, MARK = 0xB5;

// Mecanum mixing: vx = right, vy = forward, w = turn left (rollers form an X from above).
void Velocity_Controller(uint16_t angle, uint8_t velocity, int8_t rot) {
  float rad = angle * PI / 180;
  float vx = velocity * cos(rad), vy = velocity * sin(rad), w = rot;
  float wheel[4];
  wheel[FL] = vy + vx - w;
  wheel[FR] = vy - vx + w;
  wheel[BL] = vy - vx - w;
  wheel[BR] = vy + vx + w;
  float biggest = 0;
  for (uint8_t i = 0; i < 4; i++) biggest = max(biggest, fabs(wheel[i]));
  float scale = biggest > 100 ? 100 / biggest : 1;  // keep the mix, cap at full power
  float left = balance < 0 ? (100 + balance) / 100.0 : 1, right = balance > 0 ? (100 - balance) / 100.0 : 1;
  wheel[FL] *= left; wheel[BL] *= left; wheel[FR] *= right; wheel[BR] *= right;
  int8_t m[4];
  for (uint8_t i = 0; i < 4; i++) m[i] = (int8_t)(wheel[i] * scale) * wheelSign[i];
  Motors_Set(m[0], m[1], m[2], m[3]);
}

// ---- Self-driving mode ----
enum AutoState : uint8_t { AUTO_OFF, AUTO_ARMED, AUTO_COUNTDOWN, AUTO_FORWARD, AUTO_BACKUP, AUTO_TURN };
AutoState autoState = AUTO_OFF;
uint32_t autoSince = 0, autoStarted = 0, handSince = 0, badSince = 0, lastAutoReadMs = 0;
uint16_t autoDist = 0;
uint16_t batteryMv = 0;
uint8_t countdownBeeps = 0;
int8_t turnDir = 1;
bool handClear = false;  // the way in front was clear since the last arming (stops a wall re-arming it)
const uint8_t AUTO_SPEED = 35, AUTO_BACK_SPEED = 30;
const int8_t AUTO_TURN_ROT = 45;
const uint16_t AUTO_NEAR_MM = 300, AUTO_CLEAR_MM = 500, HAND_MM = 80, AUTO_LOW_MV = 6800;
const uint32_t AUTO_MAX_MS = 180000UL;

void autoSet(uint8_t s) {  // uint8_t, not AutoState: the Arduino prototype pass runs before the enum
  autoState = (AutoState)s;
  autoSince = millis();
  countdownBeeps = 0;
  if (s == AUTO_OFF) ultrasound.Color(0, 0, 0, 0, 0, 0);
  else if (s == AUTO_ARMED || s == AUTO_COUNTDOWN) ultrasound.Color(0, 0, 255, 0, 0, 255);
  else if (s == AUTO_FORWARD) ultrasound.Color(0, 255, 0, 0, 255, 0);
  else ultrasound.Color(255, 0, 0, 255, 0, 0);
  out.print("S ");
  out.println((int)s);
}

void autoStop(uint16_t beepHz) {
  if (autoState == AUTO_OFF) return;
  carSpeed = 0;
  carRot = 0;
  autoByLink = false;  // the run is over: the next one starts with a clean slate
  autoSet(AUTO_OFF);
  if (beepHz) tone(buzzerPin, beepHz, 400);
}

void autoStart() {
  if (autoState != AUTO_OFF && autoState != AUTO_ARMED) return;
  carSpeed = 0;  // the countdown is "stand still": stop a drive or wheel test that is still running
  carRot = 0;
  testMotor = -1;
  autoSet(AUTO_COUNTDOWN);
}

// Called every loop. While self-driving it sets the drive values itself and
// feeds the watchdog; when it stops, the watchdog stops the wheels as before.
void autoUpdate(uint32_t now) {
  if (now - lastAutoReadMs >= 60) {
    lastAutoReadMs = now;
    autoDist = ultrasound.GetDistance();
    if (autoDist != 0) zeroReads = 0;
    else if (zeroReads < 255) zeroReads++;
  }
  bool valid = autoDist > 0 && autoDist < 4000;

  if (autoState == AUTO_OFF) {  // watch for the hand: close for 2 s, not while driven by hand
    if (valid && autoDist > 150) handClear = true;
    if (handClear && valid && autoDist < HAND_MM && now - lastCommandMs > 2000) {
      if (!handSince) handSince = now;
      if (now - handSince >= 2000) {
        handSince = 0;
        handClear = false;
        autoByLink = false;  // armed by hand on the car, never "from the phone"
        autoSet(AUTO_ARMED);
        tone(buzzerPin, 1500, 150);
      }
    } else {
      handSince = 0;
    }
    return;
  }
  if (autoState == AUTO_ARMED) {  // wait for the hand to go away
    if (valid && autoDist > 150) { autoByLink = false; autoStart(); }
    else if (now - autoSince > 10000) autoStop(0);
    return;
  }
  if (autoState == AUTO_COUNTDOWN) {  // car stays still, three beeps a second apart
    uint32_t t = now - autoSince;
    if (countdownBeeps < 3 && t >= countdownBeeps * 1000UL) {
      tone(buzzerPin, 1200, 120);
      countdownBeeps++;
    }
    if (t >= 3000) {
      if (batteryMv < AUTO_LOW_MV) { autoStop(400); return; }
      autoStarted = now;
      badSince = 0;
      autoSet(AUTO_FORWARD);
      tone(buzzerPin, 2000, 200);
    }
    return;
  }

  // running
  if (now - autoStarted > AUTO_MAX_MS) { autoStop(700); return; }
  if (autoByLink && linkMiss >= 20) { autoStop(700); return; }  // started from the phone and the module has gone quiet: stop
  if (!valid) {
    if (!badSince) badSince = now;
    if (now - badSince > 600) { autoStop(400); return; }
  } else {
    badSince = 0;
  }

  uint16_t angle = 90;
  uint8_t speed = 0;
  int8_t rot = 0;
  if (autoState == AUTO_FORWARD) {
    if (valid && autoDist < AUTO_NEAR_MM) {
      turnDir = random(2) ? 1 : -1;
      autoSet(AUTO_BACKUP);
    } else {
      speed = AUTO_SPEED;
    }
  } else if (autoState == AUTO_BACKUP) {
    if (now - autoSince > 600) {
      autoSet(AUTO_TURN);
    } else {
      angle = 270;
      speed = AUTO_BACK_SPEED;
    }
  } else if (autoState == AUTO_TURN) {
    if (valid && autoDist > AUTO_CLEAR_MM) {
      autoSet(AUTO_FORWARD);
    } else {
      if (now - autoSince > 4000) {  // no way out this side: try the other
        turnDir = -turnDir;
        autoSince = now;
      }
      rot = AUTO_TURN_ROT * turnDir;
    }
  }
  if (!valid) { speed = 0; rot = 0; }
  carAngle = angle;
  carSpeed = speed;
  carRot = rot;
  testMotor = -1;
  lastCommandMs = now;
}

// split "X|a|b|c" into up to 3 numbers after the letter
int parseArgs(const String &cmd, long *out, int maxN) {
  int n = 0, start = cmd.indexOf('|');
  while (start >= 0 && n < maxN) {
    int next = cmd.indexOf('|', start + 1);
    String part = next < 0 ? cmd.substring(start + 1) : cmd.substring(start + 1, next);
    if (part.length() == 0) break;
    out[n++] = part.toInt();
    start = next;
  }
  return n;
}

void handle(const String &cmd) {
  long a[3] = {0, 0, 0};
  int n = parseArgs(cmd, a, 3);
  switch (cmd.charAt(0)) {
    case 'M':
      if (n < 3) return;
      autoStop(0);  // driving by hand always takes over from self-driving
      testMotor = -1;  // and from a wheel test (5 Dec 2026: the test wheel used to keep running while M commands arrived)
      carAngle = ((a[0] % 360) + 360) % 360;
      carSpeed = constrain(a[1], 0, 100);
      carRot = constrain(a[2], -100, 100);
      lastCommandMs = millis();
      break;
    case 'C':
      if (n < 3) return;
      ultrasound.Color(a[0], a[1], a[2], a[0], a[1], a[2]);
      break;
    case 'G':
      if (n < 1) return;
      claw.write(constrain(90 + a[0], 0, 180));
      break;
    case 'A':
      if (n < 1) return;
      avoidOn = a[0] != 0;
      break;
    case 'B':
      if (n < 1) return;
      balance = constrain(a[0], -30, 30);
      EEPROM.update(EE_BALANCE, (uint8_t)balance);
      EEPROM.update(EE_MARK, MARK);
      out.print("B ");
      out.println(balance);
      break;
    case 'W':  // wheel test: spin one motor alone, W|index 0..3|speed -100..100
      if (n < 2 || a[0] < 0 || a[0] > 3) return;
      autoStop(0);
      testMotor = a[0];
      testSpeed = constrain(a[1], -100, 100);
      lastCommandMs = millis();
      break;
    case 'X':  // self-driving: X|1$ starts (with the countdown), X|0$ stops
      if (n < 1) return;
      if (a[0]) {
        if (fromLink && millis() < 2000) return;  // a start that was tapped before the car was switched on does not count
        if (autoState == AUTO_OFF || autoState == AUTO_ARMED) autoByLink = fromLink;
        autoStart();
      } else {
        autoStop(0);
      }
      break;
    default:
      return;
  }
}

void setup() {
  Serial.begin(9600);
  radio.begin(9600);
  out.println("CAR BOOT");          // printed before anything that draws power
  Wire.setWireTimeout(3000, true);     // a stuck sensor cable can't freeze the car
  for (uint8_t i = 0; i < 4; i++) {
    pinMode(motordirectionPin[i], OUTPUT);
    pinMode(motorpwmPin[i], OUTPUT);
    digitalWrite(motorpwmPin[i], LOW);
  }
  claw.attach(servoPin);
  claw.write(90);
  ultrasound.Color(0, 0, 0, 0, 0, 0);
  tone(buzzerPin, 1200);
  delay(100);
  noTone(buzzerPin);
  if (EEPROM.read(EE_MARK) == MARK) balance = constrain((int8_t)EEPROM.read(EE_BALANCE), -30, 30);
  batteryMv = analogRead(A3) * 0.02989 * 1000;
  randomSeed(analogRead(A0) ^ micros());
  out.println("CAR READY");
  out.print("B ");
  out.println(balance);
}

// One received character, from the USB cable or the radio, each with its own buffer.
void feed(char c, String &buf) {
  if (!fromLink) {  // the R report is for the USB cable and the radio; Wi-Fi bytes are not counted (5 Dec 2026)
    rxCount++;
    if (rxLastN == sizeof(rxLast)) {
      memmove(rxLast, rxLast + 1, sizeof(rxLast) - 1);
      rxLastN--;
    }
    rxLast[rxLastN++] = (uint8_t)c;
  }
  if (c == '$') {
    handle(buf);
    buf = "";
  } else if (buf.length() < 24) {
    buf += c;
  }
}

void loop() {
  radioPump();  // at most one radio byte per pass
  while (Serial.available()) feed(Serial.read(), rx);
  while (radio.available()) feed(radio.read(), rxRadio);

  // Wi-Fi module: ask for a waiting command. This must stay ABOVE "now = millis()"
  // like the two readers above: a command stamps its own time, and that time must
  // never be later than "now" (or the countdown and the watchdog sums go wrong).
  uint32_t linkNow = millis();
  if (linkNow - lastLinkMs >= (linkMiss >= 20 ? 500UL : 50UL)) {
    lastLinkMs = linkNow;
    if (Wire.requestFrom(LINK_ADDR, LINK_LEN) == LINK_LEN) {
      linkMiss = 0;
      rxLink = "";  // each read stands alone: nothing left over from an earlier, broken read can be run
      fromLink = true;
      while (Wire.available()) {
        uint8_t c = Wire.read();
        if (c < 0x80) feed((char)c, rxLink);
      }
      fromLink = false;
      rxLink = "";  // a command without its closing '$' is thrown away
    } else {
      while (Wire.available()) Wire.read();
      if (linkMiss < 255) linkMiss++;
    }
  }

  uint32_t now = millis();
  autoUpdate(now);
  if (now - lastCommandMs > WATCHDOG_MS) {
    carSpeed = 0;
    carRot = 0;
    testMotor = -1;
  }

  if (now - lastReportMs >= 250) {
    lastReportMs = now;
    distanceMm = ultrasound.Filter();
    int mv = analogRead(A3) * 0.02989 * 1000;
    batteryMv = mv;
    out.print("T ");
    out.print(distanceMm);
    out.print(' ');
    out.print(mv);
    out.print(' ');
    out.println(braking ? 1 : 0);
    if (linkMiss < 20) {  // the same readings to the Wi-Fi module
      Wire.beginTransmission(LINK_ADDR);
      Wire.write((uint8_t)'T');
      Wire.write(lowByte(distanceMm));
      Wire.write(highByte(distanceMm));
      Wire.write(lowByte(mv));
      Wire.write(highByte(mv));
      Wire.write((uint8_t)((braking ? 1 : 0) | ((uint8_t)autoState << 1) | (avoidOn ? 0x10 : 0) |
                           ((autoByLink && autoState >= AUTO_COUNTDOWN) ? 0x20 : 0)));
      Wire.write((uint8_t)balance);
      Wire.endTransmission();
    }
  }

  if (now - lastRxReportMs >= 1000) {
    lastRxReportMs = now;
    if (rxCount) {
      out.print("R ");
      out.print(rxCount);
      out.print(' ');
      for (uint8_t i = 0; i < rxLastN; i++) {
        if (rxLast[i] < 16) out.print('0');
        out.print(rxLast[i], HEX);
      }
      out.println();
      rxCount = 0;
      rxLastN = 0;
    }
  }

  // brake: block any forward component when an obstacle is close
  bool forward = carSpeed > 0 && sin(carAngle * PI / 180) > 0.3;
  bool close = distanceMm > 0 && distanceMm < BRAKE_MM;
  bool noSensor = zeroReads >= 5;  // the sensor has given nothing for 0.3 s: with the avoid brake on, that brakes too
  bool brakeNow = avoidOn && forward && (close || noSensor);
  if (brakeNow && !braking) tone(buzzerPin, 900, 120);
  braking = brakeNow;

  if (testMotor >= 0) {
    int8_t m[4] = {0, 0, 0, 0};
    m[testMotor] = testSpeed;
    Motors_Set(m[0], m[1], m[2], m[3]);
    return;
  }
  Velocity_Controller(carAngle, braking ? 0 : carSpeed, carRot);
}
