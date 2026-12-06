#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
uint64_t sim_us = 0; uint8_t SREG = 0; uint16_t TCNT1 = 10000;
int sim_pin[20]; int sim_adc_a3 = 251 /* 7.5 V */; int sim_last_tone = 0;
std::string sim_serial_out, sim_serial_in;
SerialT Serial; EEPROMT EEPROM; WireT Wire;
bool sim_line_present = true, sim_link_present = true, sim_us_present = true;
uint8_t sim_line_bits = 0; uint16_t sim_dist = 800; std::string sim_link_cmd;
uint8_t sim_report[8]; int sim_report_n = 0; int sim_pass_transfers = 0, sim_pass_line = 0; uint32_t sim_pass_bus_us = 0;
long sim_line_reads = 0; int sim_line_fail_every = 0; long sim_line_tries = 0; uint8_t sim_y[3]; int sim_y_n = 0; long sim_y_writes = 0;
int sim_y_fail_next = 0; long sim_y_failed = 0, sim_y_zero = 0;
#include SKETCH

static int fails = 0, checks = 0;
static long sharedPasses = 0, sharedY = 0; static uint32_t maxBusUs = 0, maxLinePassUs = 0; static int maxSpeedSeen = 0, maxRotSeen = 0;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; printf("  FAIL: %s  (line %d)\n", msg, __LINE__); } else printf("  ok: %s\n", msg); } while (0)
static void pass() {
  sim_pass_transfers = sim_pass_line = 0; sim_pass_bus_us = 0;
  long yBefore = sim_y_writes;
  loop();
  sim_us += 600;
  if (sim_pass_line && sim_pass_transfers != sim_pass_line) sharedPasses++;
  if (sim_y_writes != yBefore && sim_pass_transfers != 1) sharedY++;
  if (sim_pass_bus_us > maxBusUs) maxBusUs = sim_pass_bus_us;
  if (sim_pass_line && sim_pass_bus_us > maxLinePassUs) maxLinePassUs = sim_pass_bus_us;
  if (lineMode != LINE_OFF) { if (carSpeed > maxSpeedSeen) maxSpeedSeen = carSpeed; if (abs(carRot) > maxRotSeen) maxRotSeen = abs(carRot); }
}
static void run(uint32_t ms) { uint64_t end = sim_us + (uint64_t)ms * 1000; while (sim_us < end) pass(); }
// run until cond or timeout; returns ms taken, -1 on timeout
template <class F> static long until(F cond, uint32_t maxMs) { uint64_t t0 = sim_us; while (sim_us < t0 + (uint64_t)maxMs * 1000) { pass(); if (cond()) return (long)((sim_us - t0) / 1000); } return -1; }
static void usb(const char *c) { sim_serial_in += c; }
static int flagsLine() { return sim_report_n == 7 ? (sim_report[5] >> 6) & 3 : -1; }
static void reset() {  // back to idle between scenarios
  usb("L|0$X|0$A|0$"); sim_line_fail_every = 0; sim_us_present = true; sim_line_present = true; sim_link_present = true; sim_line_bits = 0x06; sim_dist = 800; sim_adc_a3 = 251;
  run(6000);  // also lets a kept stop reason run out
}
static void startOnLine() { sim_line_bits = 0x06; usb("L|1$"); until([] { return lineMode == LINE_RUN; }, 4000); }

int sim_tone_n = 0; uint32_t sim_tone_ms[16]; unsigned sim_tone_hz[16];
static int yReason() { return sim_y_n == 3 ? sim_y[1] : -1; }

int main() {
  setup(); run(2500);
  CHECK(lineMode == LINE_OFF && sim_line_reads == 0, "idle: the line sensor is never read (no extra bus traffic)");
  CHECK(sim_y_writes == 0, "idle: no 'Y' write either");

  printf("1. sensor absent\n");
  sim_line_present = false; maxSpeedSeen = 0; maxRotSeen = 0; sim_serial_out.clear();
  usb("L|1$"); long t = until([] { return lineMode == LINE_OFF && lineWhy == LINE_WHY_NO_SENSOR; }, 2000);
  printf("  stopped after %ld ms\n", t);
  CHECK(t >= 0 && t < 450, "refuses to start within 0.45 s, reason = sensor not found");
  CHECK(maxSpeedSeen == 0 && maxRotSeen == 0, "wheels never driven");
  CHECK(sim_serial_out.find("L 1 ----") != std::string::npos && sim_serial_out.find("L 2 ---- sensor") != std::string::npos, "USB: 'L 1 ----' after the failed first read, then 'L 2 ---- sensor' (A10/A11)");
  run(300); CHECK(flagsLine() == 2, "report flag bits 6-7 = 2");
  CHECK((sim_report[5] & 0x3F) == 0, "report flag bits 0-5 unchanged (idle, avoid off)");
  CHECK(sim_report_n == 7, "the T report is still exactly 7 bytes");
  CHECK(yReason() == LINE_STOP_SENSOR && sim_y[2] == 0, "'Y' write: reason 4 (sensor), not started over the link");
  sim_serial_out.clear(); long z0 = sim_y_zero;
  run(5200); CHECK(flagsLine() == 0, "reason cleared after 5 s");
  CHECK(yReason() == 0, "'Y' write: reason back to 0 after 5 s");
  CHECK(sim_serial_out.find("L 0 ----") != std::string::npos, "A9: the kept code running out is printed (L 0)");
  long r0 = sim_line_reads; long y0 = sim_y_writes; run(1000); CHECK(sim_line_reads == r0 && lineMode == LINE_OFF, "no more sensor traffic after it stopped");
  { long rep = sim_y_zero - z0; printf("  'Y' with nothing to say sent %ld times in all\n", rep);
    CHECK(rep >= 3 && rep <= 6 && yReason() == 0, "R6: the final 'nothing to say' 'Y' is repeated for about a second"); }
  y0 = sim_y_writes; run(1000); CHECK(sim_y_writes == y0, "no more 'Y' writes a second after there is nothing to say");

  printf("2. start on the line (A10, A13), steer, lose the line\n");
  reset(); sim_line_bits = 0x06; maxSpeedSeen = 0; sim_serial_out.clear(); sim_tone_n = 0; uint32_t t0 = millis();
  usb("L|1$"); run(100);
  CHECK(sim_serial_out.find("L 1 0110") != std::string::npos && sim_serial_out.find("L 1 ----") == std::string::npos, "A10: start prints 'L 1 0110' (after the first read), never 'L 1 ----'");
  run(400);
  CHECK(lineMode == LINE_CHECK && carSpeed == 0 && carRot == 0, "0.5 s after L|1: still checking, standing still");
  CHECK(flagsLine() == 1, "report flag = 1 while checking");
  run(2300); CHECK(lineMode == LINE_CHECK && maxSpeedSeen == 0, "2.8 s after L|1: still standing still (A13)");
  t = until([] { return lineMode == LINE_RUN; }, 1000); CHECK(t >= 0, "runs after the 3 s check");
  { int n1200 = 0; bool spaced = true; uint32_t prev = 0;
    for (int i = 0; i < sim_tone_n && i < 16; i++) if (sim_tone_hz[i] == 1200) { if (n1200 && sim_tone_ms[i] - prev < 900) spaced = false; prev = sim_tone_ms[i]; n1200++; }
    printf("  beeps: %d at 1200 Hz, first at +%u ms\n", n1200, sim_tone_n ? sim_tone_ms[0] - t0 : 0);
    CHECK(n1200 == 3 && spaced && sim_last_tone == 2000, "A13: three beeps a second apart while standing still, then the high beep"); }
  run(100); CHECK(carSpeed == LINE_SPEED && carRot == 0 && carAngle == 90, "centre (0110): forward 28, no turn");
  sim_line_bits = 0x02; run(100); CHECK(carSpeed == LINE_SLOW && carRot == LINE_STEER, "left-middle probe only: slower, turn left (+)");
  sim_line_bits = 0x04; run(100); CHECK(carSpeed == LINE_SLOW && carRot == -LINE_STEER, "right-middle probe only: slower, turn right (-)");
  sim_line_bits = 0x01; run(100); CHECK(carSpeed == 0 && carRot == LINE_SPIN, "far-left probe only: turn left on the spot");
  sim_line_bits = 0x08; run(100); CHECK(carSpeed == 0 && carRot == -LINE_SPIN, "far-right probe only: turn right on the spot");
  sim_line_bits = 0x00; run(500); CHECK(lineMode == LINE_RUN && carSpeed == 0 && carRot == -LINE_SPIN, "lost 0.5 s: no forward drive, still searching to the side it left");
  t = until([] { return lineMode == LINE_OFF; }, 1500); printf("  off %ld ms later\n", t);
  CHECK(t >= 0 && t <= 600 && lineWhy == LINE_WHY_LOST && lineReason == LINE_STOP_LOST, "lost for about 1 s: mode ends, code 3, reason lost");
  run(700); CHECK(carSpeed == 0 && carRot == 0, "wheels stopped afterwards");
  CHECK(flagsLine() == 3 && yReason() == LINE_STOP_LOST, "report flag = 3, 'Y' reason 5");
  CHECK(maxSpeedSeen <= 35, "speed never above 35");

  printf("3. corners keep the side (A6), outer probes alone (A2)\n");
  reset(); startOnLine();
  sim_line_bits = 0x07; run(100); CHECK(carSpeed == LINE_SPEED && lineSide == 1, "0x07 (left corner): straight on, side remembered as left");
  sim_line_bits = 0x00; run(200); CHECK(carSpeed == 0 && carRot == LINE_SPIN, "then lost: turns LEFT on the spot (was: stood still)");
  sim_line_bits = 0x06; run(100); sim_line_bits = 0x0E; run(100); CHECK(lineSide == -1, "0x0E (right corner): side remembered as right");
  sim_line_bits = 0x00; run(200); CHECK(carSpeed == 0 && carRot == -LINE_SPIN, "then lost: turns RIGHT on the spot");
  sim_line_bits = 0x06; run(200);
  sim_line_bits = 0x09; run(500); CHECK(lineMode == LINE_RUN && carSpeed == 0 && carRot == 0, "0x09: stands still");
  t = until([] { return lineMode == LINE_OFF; }, 1500); CHECK(t >= 0 && t <= 700 && lineWhy == LINE_WHY_LOST, "0x09 for about 1 s: ends as line lost (A2: no longer counts as seen)");

  printf("4. all four probes dark (A4)\n");
  reset(); startOnLine(); CHECK(lineMode == LINE_RUN, "running");
  sim_line_bits = 0x0F; run(60); CHECK(carSpeed == LINE_ALL_SPEED && carSpeed < LINE_SPEED && carRot == 0, "all four dark: wheels NOT at line speed (A4)");
  CHECK(LINE_ALL_SPEED == LINE_SLOW && carSpeed == LINE_SLOW && carRot == 0 && carAngle == 90, "R2: all four dark: straight on at LINE_SLOW (20), no turn (a crossing can pass)");
  run(90); sim_line_bits = 0x06; run(300); CHECK(lineMode == LINE_RUN, "a short all-dark (0.15 s) does not end it");
  sim_line_bits = 0x0F; t = until([] { return lineMode == LINE_OFF; }, 1500); printf("  off after %ld ms\n", t);
  CHECK(t >= 250 && t <= 450 && lineWhy == LINE_WHY_NONE && lineReason == LINE_STOP_END, "all four for 0.3 s (end mark / lifted): mode ends, reason end");
  run(100); CHECK(carSpeed == 0 && carRot == 0, "R2: wheels still after the end");
  { // R2: a lifted car (all dark): wheels at 20 % for at most 0.3 s, never faster, then still
    reset(); startOnLine(); run(100); sim_line_bits = 0x0F; uint32_t moved = 0; int top = 0;
    for (int i = 0; i < 2000 && lineMode == LINE_RUN; i++) { uint64_t a = sim_us; pass(); if (carSpeed) { moved += (uint32_t)((sim_us - a) / 100); if (carSpeed > top) top = carSpeed; } }
    printf("  lifted car / table edge: wheels turned for %u ms at most %d %%\n", moved / 10, top);
    CHECK(moved / 10 <= 320 && top <= LINE_SLOW && lineReason == LINE_STOP_END, "R2: lifted / edge: at most 0.3 s at no more than 20 %, then the run ends (End of the line)"); }
  // R2: the holds still win while all four are dark
  reset(); startOnLine(); sim_line_bits = 0x0F; sim_dist = 150; run(100); CHECK(carSpeed == 0 && carRot == 0, "R2: all dark + something in front: wheels still (the obstacle hold wins)");
  reset(); startOnLine(); sim_line_bits = 0x0F; sim_us_present = false; run(100); CHECK(carSpeed == 0 && carRot == 0, "R2: all dark + no distance reading: wheels still");
  reset(); startOnLine(); sim_line_bits = 0x0F; sim_line_fail_every = 1; run(60); CHECK(carSpeed == 0 && carRot == 0, "R2: all dark + failed sensor reads: wheels still"); sim_line_fail_every = 0;
  reset(); startOnLine(); usb("A|1$"); run(100); sim_line_bits = 0x0F; sim_dist = 150; run(300); CHECK(carSpeed == 0 && carRot == 0, "R2: all dark + avoid brake + something in front: wheels still");
  // review 3 F1: 0x0F flickering with 0x00 / 0x09 (probes at threshold, e.g. over a table edge) must end, not creep on
  for (uint8_t other : {(uint8_t)0x00, (uint8_t)0x09}) {
    reset(); startOnLine(); run(100); uint64_t a0 = sim_us; bool dark = true;
    long tf = until([&] { if ((sim_us - a0) / 1000 >= 100) { a0 = sim_us; dark = !dark; sim_line_bits = dark ? 0x0F : other; } return lineMode == LINE_OFF; }, 5000);
    if (tf < 0) { sim_line_bits = 0x0F; dark = true; }
    printf("  0x0F / 0x%02X flicker every 0.1 s: off after %ld ms\n", other, tf);
    CHECK(tf >= 0 && tf <= 1150 && lineReason == LINE_STOP_LOST, other ? "F1: 0x0F/0x09 flicker ends within about 1 s (line lost), never creeps on"
                                                                         : "F1: 0x0F/0x00 flicker ends within about 1 s (line lost), never creeps on");
  }
  reset(); startOnLine(); run(200); sim_line_bits = 0x0F; run(150); sim_line_bits = 0x06; run(2000);
  CHECK(lineMode == LINE_RUN, "F1: a normal crossing (line, 0.15 s all dark, line) still passes and it keeps following");
  reset(); startOnLine(); run(200); sim_line_bits = 0x0F; run(270); sim_line_bits = 0x06; run(1500);
  CHECK(lineMode == LINE_RUN, "F1: a long all-dark just under 0.3 s does not trip the lost rule");
  reset(); startOnLine(); run(200); sim_line_bits = 0x0F; t = until([] { return lineMode == LINE_OFF; }, 2000);
  CHECK(t >= 250 && t <= 450 && lineReason == LINE_STOP_END, "F1: an unbroken all-dark still ends as end of the line at 0.3 s, not as line lost");
  reset(); sim_line_bits = 0x0F; maxSpeedSeen = 0; usb("L|1$"); run(3300); CHECK(lineMode == LINE_OFF && lineWhy == LINE_WHY_LOST && maxSpeedSeen == 0, "start in the air / all dark: refused, never moved");
  reset(); sim_line_bits = 0x00; maxSpeedSeen = 0; usb("L|1$"); run(3300); CHECK(lineMode == LINE_OFF && lineWhy == LINE_WHY_LOST && maxSpeedSeen == 0, "start with no line under the car: refused, never moved");

  printf("5. failed reads (A5)\n");
  reset(); startOnLine(); sim_line_bits = 0x04; run(100);
  { bool spun = false; sim_line_fail_every = 7; for (int i = 0; i < 300 && lineMode == LINE_RUN; i++) { pass(); if (!lineOk && (carRot == LINE_SPIN || carRot == -LINE_SPIN || carSpeed)) spun = true; }
    CHECK(!spun, "a failed read never spins or drives (wheels still for that moment)"); }
  sim_line_fail_every = 0; reset(); startOnLine(); sim_line_fail_every = 12; run(3000);
  CHECK(lineMode == LINE_RUN, "an occasional failed read (1 in 12) does not end the run");
  sim_line_fail_every = 2; t = until([] { return lineMode == LINE_OFF; }, 3000); printf("  every second read failing: off after %ld ms\n", t);
  CHECK(t >= 0 && t <= 700 && lineWhy == LINE_WHY_NO_SENSOR && lineReason == LINE_STOP_SENSOR, "failures alternating with good reads end the run (code 2, reason sensor)");
  sim_line_fail_every = 0;

  printf("6. something in front (A1/A2), avoid brake OFF\n");
  reset(); startOnLine(); run(200); CHECK(carSpeed == LINE_SPEED && !avoidOn, "clear road, avoid brake off: drives");
  sim_dist = 150; t = until([] { return carSpeed == 0 && carRot == 0; }, 500); printf("  wheels still %ld ms after the obstacle\n", t);
  CHECK(t >= 0 && t <= 70, "obstacle at 15 cm: wheels still within one distance read (60 ms)");
  sim_dist = 250; run(300); CHECK(lineMode == LINE_RUN && carSpeed == 0, "at 25 cm (not yet past 30 cm): still holding");
  sim_dist = 800; run(100); CHECK(lineMode == LINE_RUN && carSpeed == LINE_SPEED, "cleared within the second: carries on");
  sim_dist = 150; t = until([] { return lineMode == LINE_OFF; }, 2000); printf("  run ended %ld ms after the obstacle came back\n", t);
  CHECK(t >= 900 && t <= 1150 && lineReason == LINE_STOP_BLOCKED, "obstacle stays about 1 s: the run ENDS, reason blocked");
  sim_dist = 800; run(1500); CHECK(lineMode == LINE_OFF && carSpeed == 0, "obstacle gone afterwards: does NOT drive off");
  CHECK(yReason() == LINE_STOP_BLOCKED, "'Y' reason 2 (something in the way)");
  printf("   ... avoid brake ON\n");
  reset(); usb("A|1$"); startOnLine(); run(300); CHECK(!braking && carSpeed == LINE_SPEED, "clear road: drives");
  sim_dist = 150; run(100); CHECK(carSpeed == 0 && carRot == 0, "obstacle: wheels still (rot too, not only speed)");
  t = until([] { return lineMode == LINE_OFF; }, 2000); CHECK(t >= 0 && lineReason == LINE_STOP_BLOCKED, "and the run ends after about 1 s");
  reset(); sim_dist = 150; maxSpeedSeen = 0; startOnLine(); CHECK(lineMode == LINE_OFF && lineReason == LINE_STOP_BLOCKED && maxSpeedSeen == 0, "something in front at the start: refused, never moved");
  { // review 3 F2: while the avoid brake holds a following car, "braking" (report bit 0) stays on steadily, one beep
    reset(); usb("A|1$"); startOnLine(); run(300); sim_tone_n = 0; sim_dist = 150;
    long on = 0, flips = 0, late = 0, lateBit = 0; bool was = braking; uint64_t onAt = 0;
    while (lineMode == LINE_RUN) { pass(); if (braking != was) { if (braking) { flips++; onAt = sim_us; } was = braking; }
      if (braking) { on++; if (sim_us - onAt > 260000) { late++; if (sim_report[5] & 1) lateBit++; } } }
    int beeps900 = 0; for (int i = 0; i < sim_tone_n && i < 16; i++) if (sim_tone_hz[i] == 900) beeps900++;
    printf("  held by the avoid brake: braking on in %ld passes, %ld times switched on, report bit 0 set in %ld of %ld passes a report after it came on, %d brake beeps\n", on, flips, lateBit, late, beeps900);
    CHECK(on > 100 && flips == 1 && beeps900 == 1, "F2: while following and held by the avoid brake, braking comes on once and stays on (no chatter) and beeps once");
    CHECK(late > 0 && lateBit == late, "F2: ... and the report's bit 0 (page 'Braking') shows it from the next report on");
    run(300); CHECK(!braking && lineMode == LINE_OFF, "F2: braking clears once the run has ended (wheels still)"); }
  { reset(); usb("A|1$"); run(100); sim_dist = 150; sim_line_bits = 0x06; usb("L|1$"); bool any = false;
    for (int i = 0; i < 4000 && lineMode != LINE_RUN && (lineMode == LINE_CHECK || i < 10); i++) { pass(); if (lineMode == LINE_CHECK && braking) any = true; }
    CHECK(!any, "F2: no 'Braking' during the 3 s start check (standing still)"); }
  for (uint8_t bits : {(uint8_t)0x02, (uint8_t)0x01}) {  // R4: object leaves from very close; the brake's averaged reading lags the raw one
    reset(); usb("A|1$"); startOnLine(); sim_line_bits = bits; run(200);
    sim_dist = 50; run(700); sim_dist = 400;   // 0.7 s at 5 cm fills the brake's 3-reading average
    long turning = 0, window = 0;
    for (int i = 0; i < 2000; i++) { pass(); if (distanceMm > 0 && distanceMm < BRAKE_MM && !lineNear) { window++; if (carRot != 0 || carSpeed != 0) turning++; } }
    printf("  bits %02X: %ld passes with the averaged reading under 20 cm after the raw one cleared; wheels moving in %ld\n", bits, window, turning);
    CHECK(window > 0 && turning == 0, bits == 0x02 ? "R4: avoid brake holding (averaged reading) while steering: turn held too, wheels still"
                                                   : "R4: avoid brake holding while spinning to the line: spin held too");
    CHECK(lineMode == LINE_RUN && carRot != 0, "R4: ... and it carries on once the brake lets go");
  }

  printf("7. distance sensor gives nothing\n");
  reset(); startOnLine(); sim_us_present = false; t = until([] { return carSpeed == 0; }, 500);
  CHECK(t >= 0 && t <= 70, "no distance reading: wheels still at once");
  t = until([] { return lineMode == LINE_OFF; }, 2000); printf("  ended %ld ms later\n", t);
  CHECK(t >= 0 && t <= 700 && lineReason == LINE_STOP_BLIND, "none for 0.6 s: the run ends, reason blind");
  sim_us_present = true;
  reset(); sim_dist = 5000; startOnLine(); run(500); CHECK(lineMode == LINE_RUN && carSpeed == LINE_SPEED, "nothing within 4 m counts as clear (keeps following)");

  printf("8. commands that end it / the two modes exclude each other\n");
  reset(); startOnLine(); usb("L|0$"); run(20); CHECK(lineMode == LINE_OFF && carSpeed == 0 && lineReason == LINE_STOP_CMD, "L|0 stops (reason 0)");
  reset(); startOnLine(); usb("X|0$"); run(20); CHECK(lineMode == LINE_OFF && carSpeed == 0, "X|0 stops it too");
  reset(); startOnLine(); usb("M|90|0|0$"); run(20); CHECK(lineMode == LINE_OFF && carSpeed == 0, "M stop (the red STOP's command) stops");
  reset(); startOnLine(); usb("M|0|30|0$"); run(20); CHECK(lineMode == LINE_OFF && carSpeed == 30 && carAngle == 0, "manual drive takes over");
  run(700); CHECK(carSpeed == 0, "and the watchdog still stops the manual drive after 0.5 s");
  reset(); startOnLine(); usb("W|1|20$"); run(20); CHECK(lineMode == LINE_OFF && testMotor == 1, "wheel test takes over");
  reset(); startOnLine(); usb("X|1$"); run(20); CHECK(lineMode == LINE_OFF && autoState == AUTO_COUNTDOWN && carSpeed == 0, "X|1 ends follow line and starts the self-driving countdown");
  run(3500); CHECK(autoState == AUTO_FORWARD && carSpeed == AUTO_SPEED, "self-driving then drives as before");
  usb("L|1$"); run(20); CHECK(autoState == AUTO_OFF && lineMode == LINE_CHECK && carSpeed == 0, "L|1 during self-driving: self-driving ends, line check starts, standing still");
  run(3200); CHECK(lineMode == LINE_RUN && autoState == AUTO_OFF, "then follows the line");

  printf("9. started over the link; link lost; 'Y' says so (B2)\n");
  reset(); sim_line_bits = 0x06; sim_link_cmd = "L|1"; t = until([] { return lineMode != LINE_OFF; }, 300);
  CHECK(t >= 0 && lineByLink, "L|1 from the Wi-Fi module starts it, marked as started over the link");
  run(300); CHECK(sim_y_n == 3 && sim_y[2] == 1, "'Y' write says: started over the link");
  run(3300); CHECK(lineMode == LINE_RUN, "running");
  sim_link_present = false; t = until([] { return lineMode == LINE_OFF; }, 3000); printf("  off %ld ms after the module went quiet\n", t);
  CHECK(t >= 0 && t <= 1200 && lineWhy == LINE_WHY_NONE && lineReason == LINE_STOP_LINK, "module quiet: stops in about 1 s, reason link");
  reset(); startOnLine(); run(300); CHECK(sim_y_n == 3 && sim_y[2] == 0 && (lineYKey & 0x80), "started by USB: 'Y' says not over the link");
  sim_link_present = false; run(3000); CHECK(lineMode == LINE_RUN && !lineByLink, "started by USB: keeps running without the module (as self-driving does)");
  reset(); sim_link_cmd = "L|0"; startOnLine(); sim_link_cmd = "L|0"; t = until([] { return lineMode == LINE_OFF; }, 300); CHECK(t >= 0, "L|0 from the module stops it");

  printf("10. sensor dies while following\n");
  reset(); startOnLine(); sim_line_present = false; t = until([] { return lineMode == LINE_OFF; }, 2000); printf("  off after %ld ms\n", t);
  CHECK(t >= 0 && t <= 450 && lineWhy == LINE_WHY_NO_SENSOR, "stops within 0.45 s, reason = sensor not found");

  printf("11. low battery, time limit, sensor test (A15)\n");
  reset(); sim_adc_a3 = 220; run(600); sim_line_bits = 0x06; maxSpeedSeen = 0; usb("L|1$"); run(3500);
  CHECK(lineMode == LINE_OFF && maxSpeedSeen == 0 && lineReason == LINE_STOP_BATTERY && yReason() == LINE_STOP_BATTERY, "below 6.8 V: does not start, reason battery");
  reset(); startOnLine(); run(179000); CHECK(lineMode == LINE_RUN, "still on just before 3 min"); run(2500); CHECK(lineMode == LINE_OFF && lineReason == LINE_STOP_TIME, "off after 3 min, reason time");
  reset(); sim_serial_out.clear(); sim_line_bits = 0x03; usb("L|2$"); run(600);
  CHECK(sim_serial_out.find("L 0 1100") != std::string::npos && carSpeed == 0, "L|2 prints the probes (far left first) and does not drive");
  sim_line_present = false; sim_serial_out.clear(); run(600); CHECK(sim_serial_out.find("L 0 ----") != std::string::npos, "sensor test with no sensor prints ----");
  usb("L|0$"); run(300); r0 = sim_line_reads; sim_line_present = true; run(500); CHECK(sim_line_reads == r0, "L|0 ends the sensor test");
  reset(); usb("L|2$"); run(300); startOnLine(); sim_serial_out.clear();
  t = until([] { return !lineWatch; }, 62000); printf("  sensor test ended %ld ms after following began\n", t);
  { size_t lastPrint = sim_serial_out.rfind("L 1 "); bool endPrinted = lastPrint != std::string::npos && sim_serial_out.find("\n", lastPrint) == sim_serial_out.size() - 1;
    sim_serial_out.clear(); run(2000);
    CHECK(t > 0 && lineMode == LINE_RUN && endPrinted && sim_serial_out.find("L 1 ") == std::string::npos, "A15: the 60 s test ends while following (end printed), no prints after it"); }
  printf("13. 'Y' writes the module refuses (R6)\n");
  { reset(); long f0 = sim_y_failed; sim_y_fail_next = 2; uint32_t ts = millis(); long w0 = sim_y_writes; usb("L|1$");
    long t1 = until([&] { return sim_y_writes > w0; }, 1000);
    printf("  first 'Y' of the run taken %ld ms after L|1 (2 refused first)\n", t1);
    CHECK(sim_y_failed - f0 == 2 && t1 >= 0 && t1 < 100 && (lineYKey & 0x80), "R6: refused 'Y' writes are not marked as sent: tried again within 0.1 s (not 0.25 s) until taken");
    (void)ts; }
  { reset(); startOnLine(); sim_line_bits = 0x00;   // a run that ends with a kept reason (line lost)
    until([] { return lineMode == LINE_OFF; }, 2000); run(300);
    CHECK(yReason() == LINE_STOP_LOST, "'Y' reason 5 after line lost");
    run(4500); sim_y_fail_next = 1; long f0 = sim_y_failed;   // the first 'nothing to say' after the 5 s will be refused
    long tf = until([&] { return sim_y_failed > f0; }, 1000);
    long t2 = until([] { return yReason() == 0; }, 2000);
    printf("  first 'nothing to say' refused %ld ms after the check; taken %ld ms after that\n", tf, t2);
    CHECK(tf >= 0 && t2 >= 0 && t2 < 100 && yReason() == 0, "R6: a refused final 'nothing to say' is sent again within 0.1 s (the module does not keep the old reason)"); }
  { reset(); startOnLine(); long f0 = sim_y_failed; sim_y_fail_next = 1000; run(1000);
    long tries = sim_y_failed - f0; sim_y_fail_next = 0;
    printf("  module refusing every 'Y' for 1 s: %ld tries\n", tries);
    CHECK(tries >= 20 && tries <= 41, "R6: a module that refuses every 'Y' is tried at most every 25 ms, not in every pass");
    run(500); CHECK(lineMode == LINE_RUN, "R6: ... and following carries on"); }

  printf("12. bus budget\n");
  printf("  passes where a line read shared the pass with another transfer: %ld\n", sharedPasses);
  printf("  passes where the 'Y' write shared the pass with another transfer: %ld\n", sharedY);
  printf("  longest bus time in one pass: %u us; longest pass containing a line read: %u us\n", maxBusUs, maxLinePassUs);
  CHECK(sharedPasses == 0, "the line sensor is never read in the same pass as another I2C transfer");
  CHECK(sharedY == 0, "the 'Y' write is never in the same pass as another I2C transfer");
  reset(); startOnLine(); r0 = sim_line_reads; y0 = sim_y_writes; long a0 = 0; run(10000);
  printf("  line reads per second while following: %.1f; 'Y' writes per second: %.1f\n", (sim_line_reads - r0) / 10.0, (sim_y_writes - y0) / 10.0);
  CHECK((sim_line_reads - r0) / 10.0 > 30 && (sim_line_reads - r0) / 10.0 <= 40, "30-40 reads a second");
  CHECK((sim_y_writes - y0) / 10.0 >= 3 && (sim_y_writes - y0) / 10.0 <= 4.5, "'Y' about 4 times a second while following");
  (void)a0;

  printf("\n%d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
