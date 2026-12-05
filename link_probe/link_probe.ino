/*
 * Cable probe for the Hiwonder AI module (ESP32-S3) on the miniAuto car.
 * Finds out what each wire of the module's 5-pin cable carries.
 * Wi-Fi and Bluetooth stay off. Talks over USB only (115200 baud).
 *
 * What Hiwonder's own firmware says about the cable (read out of the backup):
 *   GPIO 44 = serial in (the module only listens, 115200 baud in their program)
 *   GPIO 38 = I2C data, GPIO 48 = I2C clock (the module answers as device 0x55)
 *   It never sends serial on any pin.
 * This program checks that on the real cable.
 *
 * Commands (one per line):
 *   SCAN              watch the pins for 3 s: who is talking, how fast, and decode it
 *   PULL              which pins are held high or low by something on the car
 *   LISTEN pin baud   print what arrives on a pin for 2 s
 *   SEND pin          send "$B|8$" at 9600 on a quiet pin (open drain, never forces a line high)
 *   SLAVE addr        answer on the I2C wires (38/48) as device <addr> and count the calls
 *   SLAVEOFF          stop answering
 * SCAN and PULL only read the pins. SEND refuses a pin that showed activity.
 */
#include <Arduino.h>
#include <Wire.h>
#include "soc/gpio_reg.h"
#include "soc/soc.h"
#include "esp_cpu.h"
#include "driver/gpio.h"

static const uint8_t PINS[] = {3, 38, 40, 43, 44, 48};
static const uint8_t NPINS = sizeof(PINS);
static const uint8_t I2C_SDA_PIN = 38, I2C_SCL_PIN = 48;

// One sample of all watched pins in a single word: GPIO3 in bit 0, GPIO 32+n in bit n.
static const uint32_t HI_MASK = (1u << 6) | (1u << 8) | (1u << 11) | (1u << 12) | (1u << 16);
static inline uint32_t bitOf(uint8_t pin) { return pin == 3 ? 1u : (1u << (pin - 32)); }
static inline uint32_t IRAM_ATTR sampleAll() {
  return (REG_READ(GPIO_IN1_REG) & HI_MASK) | ((REG_READ(GPIO_IN_REG) >> 3) & 1u);
}

struct Ev { uint32_t t; uint32_t v; };
static Ev *ev;
static const int EV_MAX = 6000;
static uint32_t cyclesPerUs;

// Per-pin totals over a scan
static uint32_t edges[NPINS], minPulseCy[NPINS], highSamples[NPINS], samples[NPINS];
static bool sawActivity[NPINS];

// Record every change on the watched pins for `ms`, interrupts off so nothing is missed.
static int capture(uint32_t ms) {
  int n = 0;
  uint32_t limit = ms * 1000u * cyclesPerUs;
  portDISABLE_INTERRUPTS();
  uint32_t start = esp_cpu_get_cycle_count();
  uint32_t prev = sampleAll();
  ev[n].t = start; ev[n].v = prev; n++;
  for (;;) {
    uint32_t v = sampleAll();
    uint32_t t = esp_cpu_get_cycle_count();
    if (v != prev) {
      ev[n].t = t; ev[n].v = v; n++;
      prev = v;
      if (n >= EV_MAX) break;
    }
    if (t - start > limit) break;
  }
  portENABLE_INTERRUPTS();
  return n;
}

static void tally(int n) {
  for (uint8_t p = 0; p < NPINS; p++) {
    uint32_t bit = bitOf(PINS[p]);
    uint32_t lastEdge = 0; bool haveEdge = false;
    samples[p]++;
    if (ev[0].v & bit) highSamples[p]++;
    for (int i = 1; i < n; i++) {
      if ((ev[i].v ^ ev[i - 1].v) & bit) {
        edges[p]++;
        if (haveEdge) {
          uint32_t w = ev[i].t - lastEdge;
          if (w < minPulseCy[p]) minPulseCy[p] = w;
        }
        lastEdge = ev[i].t; haveEdge = true;
      }
    }
  }
}

// Decode I2C from the recorded changes. Prints up to `maxFrames` transfers.
static int decodeI2C(int n, uint8_t sdaPin, uint8_t sclPin, int maxFrames, bool print) {
  uint32_t sda = bitOf(sdaPin), scl = bitOf(sclPin);
  int frames = 0, bits = 0; uint16_t cur = 0; bool in = false; String line;
  for (int i = 1; i < n; i++) {
    uint32_t a = ev[i - 1].v, b = ev[i].v;
    bool sdaFell = (a & sda) && !(b & sda), sdaRose = !(a & sda) && (b & sda);
    bool sclRose = !(a & scl) && (b & scl);
    if ((a & scl) && (b & scl) && sdaFell) {          // START (or repeated start)
      if (in && line.length()) line += " Sr";
      else line = "S";
      in = true; bits = 0; cur = 0;
    } else if ((a & scl) && (b & scl) && sdaRose) {   // STOP
      if (in) {
        line += " P";
        if (line.length() > 5) {                        // at least one whole byte
          frames++;
          if (print && frames <= maxFrames) { Serial.print("  "); Serial.println(line); }
        }
      }
      in = false; line = "";
    } else if (in && sclRose) {
      cur = (cur << 1) | ((b & sda) ? 1 : 0);
      if (++bits == 9) {
        char buf[8];
        snprintf(buf, sizeof(buf), " %02X%c", (cur >> 1) & 0xFF, (cur & 1) ? '-' : '+');
        line += buf;
        bits = 0; cur = 0;
      }
    }
  }
  return frames;
}

static long nearestBaud(float baud) {
  const long std[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
  long best = 9600; float bestErr = 1e9;
  for (long b : std) { float e = fabsf(baud - b) / b; if (e < bestErr) { bestErr = e; best = b; } }
  return best;
}

static void printable(const uint8_t *d, size_t n) {
  for (size_t i = 0; i < n; i++) {
    uint8_t c = d[i];
    if (c == '\n') Serial.print("\\n");
    else if (c == '\r') Serial.print("\\r");
    else if (c >= 32 && c < 127) Serial.write(c);
    else Serial.printf("\\x%02X", c);
  }
}

static void listenPin(uint8_t pin, long baud, uint32_t ms) {
  static uint8_t buf[600];
  size_t n = 0;
  Serial1.begin(baud, SERIAL_8N1, pin, -1);
  uint32_t until = millis() + ms;
  while (millis() < until) {
    while (Serial1.available() && n < sizeof(buf)) buf[n++] = Serial1.read();
    delay(2);
  }
  Serial1.end();
  pinMode(pin, INPUT_PULLUP);
  Serial.printf("UART pin=%u baud=%ld bytes=%u text=\"", pin, baud, (unsigned)n);
  printable(buf, n);
  Serial.println("\"");
}

static void doPull() {
  Serial.println("PULL begin");
  for (uint8_t p = 0; p < NPINS; p++) {
    uint8_t pin = PINS[p];
    int hiDown = 0, hiUp = 0;
    pinMode(pin, INPUT_PULLDOWN);
    delay(3);
    for (int i = 0; i < 200; i++) { hiDown += digitalRead(pin); delayMicroseconds(500); }
    pinMode(pin, INPUT_PULLUP);
    delay(3);
    for (int i = 0; i < 200; i++) { hiUp += digitalRead(pin); delayMicroseconds(500); }
    const char *what = (hiDown > 150) ? "held HIGH by the car" : (hiUp < 50) ? "held LOW by the car"
                       : (hiDown < 20 && hiUp > 180) ? "free (follows my pull)" : "mixed (a signal or a weak pull)";
    Serial.printf("PULL pin=%u high_with_pulldown=%d/200 high_with_pullup=%d/200 -> %s\n", pin, hiDown, hiUp, what);
  }
  Serial.println("PULL end");
}

static void doScan() {
  for (uint8_t p = 0; p < NPINS; p++) {
    pinMode(PINS[p], INPUT_PULLUP);  // a free pin then sits quietly high instead of picking up noise
    edges[p] = 0; minPulseCy[p] = 0xFFFFFFFF; highSamples[p] = 0; samples[p] = 0;
  }
  delay(5);
  Serial.println("SCAN begin (30 windows of 100 ms)");
  int i2cFrames = 0, i2cFramesSwapped = 0, bestN = 0;
  static Ev *keep = nullptr;
  if (!keep) keep = (Ev *)malloc(sizeof(Ev) * EV_MAX);
  int keepN = 0, keepFrames = 0;
  for (int w = 0; w < 30; w++) {
    int n = capture(100);
    tally(n);
    int f = decodeI2C(n, I2C_SDA_PIN, I2C_SCL_PIN, 0, false);
    int fs = decodeI2C(n, I2C_SCL_PIN, I2C_SDA_PIN, 0, false);
    i2cFrames += f; i2cFramesSwapped += fs;
    if (keep && f > keepFrames) { memcpy(keep, ev, sizeof(Ev) * n); keepN = n; keepFrames = f; }
    if (n > bestN) bestN = n;
    delay(8);  // let USB and the system breathe
  }
  for (uint8_t p = 0; p < NPINS; p++) {
    sawActivity[p] = edges[p] > 4;
    float us = minPulseCy[p] == 0xFFFFFFFF ? 0 : (float)minPulseCy[p] / cyclesPerUs;
    Serial.printf("SCAN pin=%u edges=%lu shortest_pulse_us=%.1f idle_high=%lu/%lu", PINS[p],
                  (unsigned long)edges[p], us, (unsigned long)highSamples[p], (unsigned long)samples[p]);
    if (sawActivity[p] && us > 0) Serial.printf(" speed_if_serial=%.0f", 1e6f / us);
    Serial.println(sawActivity[p] ? "  ACTIVE" : "  quiet");
  }
  Serial.printf("I2C frames with data=%u clock=%u: %d   (swapped: %d)   busiest window: %d changes\n",
                I2C_SDA_PIN, I2C_SCL_PIN, i2cFrames, i2cFramesSwapped, bestN);
  if (keep && keepFrames) {
    Serial.println("I2C sample (S=start, P=stop, + = answered, - = no answer; EE/EF = device 0x77):");
    memcpy(ev, keep, sizeof(Ev) * keepN);
    decodeI2C(keepN, I2C_SDA_PIN, I2C_SCL_PIN, 8, true);
  }
  // Anything that looks like serial: read it properly with the UART.
  for (uint8_t p = 0; p < NPINS; p++) {
    if (!sawActivity[p]) continue;
    float us = (float)minPulseCy[p] / cyclesPerUs;
    if (us < 6) continue;                      // too fast for serial: that is the I2C clock or data
    if (PINS[p] == I2C_SDA_PIN || PINS[p] == I2C_SCL_PIN) { if (i2cFrames > 0) continue; }
    listenPin(PINS[p], nearestBaud(1e6f / us), 1300);
  }
  Serial.println("SCAN end");
}

static void doSend(uint8_t pin) {
  int idx = -1;
  for (uint8_t p = 0; p < NPINS; p++) if (PINS[p] == pin) idx = p;
  if (idx < 0) { Serial.println("SEND refused: not a cable pin"); return; }
  if (pin == 40) { Serial.println("SEND refused: pin 40 is the microphone's output"); return; }
  if (sawActivity[idx]) { Serial.println("SEND refused: something else is talking on that pin"); return; }
  Serial1.begin(9600, SERIAL_8N1, -1, pin);
  gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT_OUTPUT_OD);  // only ever pulls low
  gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY);
  delay(20);
  for (int i = 0; i < 3; i++) { Serial1.print("$B|8$"); Serial1.flush(); delay(120); }
  Serial1.end();
  pinMode(pin, INPUT_PULLUP);
  Serial.printf("SENT pin=%u \"$B|8$\" x3 at 9600\n", pin);
}

// ---- I2C slave test ----
static volatile uint32_t slaveRequests = 0, slaveReceives = 0;
static bool slaveOn = false;
static void onReq() {
  uint8_t b[18];
  memset(b, 0xFF, sizeof(b));
  Wire1.write(b, sizeof(b));
  slaveRequests = slaveRequests + 1;
}
static void onRecv(int n) {
  while (Wire1.available()) Wire1.read();
  slaveReceives = slaveReceives + 1;
}
static void slaveStart(uint8_t addr) {
  if (slaveOn) Wire1.end();
  Wire1.onRequest(onReq);
  Wire1.onReceive(onRecv);
  slaveOn = Wire1.begin(addr, I2C_SDA_PIN, I2C_SCL_PIN, 100000);
  slaveRequests = 0; slaveReceives = 0;
  Serial.printf("SLAVE %s at 0x%02X on data=%u clock=%u\n", slaveOn ? "on" : "FAILED", addr, I2C_SDA_PIN, I2C_SCL_PIN);
}

static String line;
static void handle(String cmd) {
  cmd.trim();
  if (cmd == "SCAN") {
    if (slaveOn) { Serial.println("SCAN refused: SLAVEOFF first"); return; }
    doScan();
  } else if (cmd == "PULL") {
    if (slaveOn) { Serial.println("PULL refused: SLAVEOFF first"); return; }
    doPull();
  } else if (cmd.startsWith("LISTEN ")) {
    int sp = cmd.indexOf(' ', 7);
    int pin = cmd.substring(7, sp < 0 ? cmd.length() : sp).toInt();
    long baud = sp < 0 ? 9600 : cmd.substring(sp + 1).toInt();
    listenPin(pin, baud, 2000);
  } else if (cmd.startsWith("SEND ")) {
    doSend(cmd.substring(5).toInt());
  } else if (cmd.startsWith("SLAVE ")) {
    slaveStart((uint8_t)strtol(cmd.substring(6).c_str(), nullptr, 0));
  } else if (cmd == "SLAVEOFF") {
    if (slaveOn) { Wire1.end(); slaveOn = false; }
    pinMode(I2C_SDA_PIN, INPUT_PULLUP); pinMode(I2C_SCL_PIN, INPUT_PULLUP);
    Serial.println("SLAVE off");
  } else if (cmd == "PING") {
    Serial.println("PONG probe");
  }
}

static uint32_t lastBanner = 0;
void setup() {
  Serial.begin(115200);
  cyclesPerUs = getCpuFrequencyMhz();
  ev = (Ev *)heap_caps_malloc(sizeof(Ev) * EV_MAX, MALLOC_CAP_INTERNAL);
  for (uint8_t p = 0; p < NPINS; p++) pinMode(PINS[p], INPUT_PULLUP);
  delay(1500);
  Serial.printf("PROBE READY cpu=%luMHz buffer=%s\n", (unsigned long)cyclesPerUs, ev ? "ok" : "FAILED");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { handle(line); line = ""; }
    else if (c != '\r' && line.length() < 40) line += c;
  }
  if (millis() - lastBanner > 3000) {
    lastBanner = millis();
    if (slaveOn) Serial.printf("SLAVE requests=%lu receives=%lu\n", (unsigned long)slaveRequests, (unsigned long)slaveReceives);
    else Serial.println("PROBE idle (SCAN, PULL, LISTEN pin baud, SEND pin, SLAVE addr, SLAVEOFF)");
  }
  delay(5);
}
