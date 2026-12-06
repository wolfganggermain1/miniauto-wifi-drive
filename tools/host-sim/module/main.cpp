// Host test of the Wi-Fi module's follow-line decision code (review 2, R16): the functions are copied verbatim
// from robot_wifi.ino by extract.py and run here against a simulated clock, car and phones.
#include "esp_stub.h"
#include EXTRACTED
static int checks = 0, fails = 0;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; printf("  FAIL: %s  (line %d)\n", msg, __LINE__); } else printf("  ok: %s\n", msg); } while (0)
static void tells(std::vector<uint8_t> b) { Wire1.in = b; Wire1.p = 0; onCarTells((int)b.size()); }
static void T(int line, int flagsLow = 0) { tells({'T', 0x2C, 0x01, 0x00, 0x1D, (uint8_t)(flagsLow | (line << 6)), 0}); }   // 300 mm, 7424 mV
static void Y(int why, int byLink) { tells({'Y', (uint8_t)why, (uint8_t)byLink}); }
static std::string asks() {  // the car asks once: the command handed over ("" = none)
  onCarAsks(); std::string s; if (Wire1.answer.size() > 2 && Wire1.answer[1] == '$') for (size_t i = 2; i < Wire1.answer.size() && Wire1.answer[i] != '$'; i++) s += (char)Wire1.answer[i];
  return s; }
static std::string drain() { std::string all; for (int i = 0; i < 8; i++) { std::string c = asks(); if (c.empty()) break; all += c + " "; } return all; }
static void fresh() {  // module just started, nothing waiting
  sim_ms += 60000; drain(); lineOffLeft = autoOffLeft = 0; lineOnWaiting = autoOnWaiting = false; driveWaiting = false;
  carLine = 0; carWhy = 0; carLineByLink = false; carYSeen = false; phoneEver = false; driverIp = 0; }
static std::string status(uint32_t ip) { httpd_req_t r{"", ip, ""}; onStatus(&r); return r.body; }
static std::string field(const std::string &j, const char *k) { std::string key = std::string("\"") + k + "\":"; size_t a = j.find(key); if (a == std::string::npos) return "missing"; a += key.size(); return j.substr(a, j.find_first_of(",}", a) - a); }
static std::string req(esp_err_t (*h)(httpd_req_t *), std::string q, uint32_t ip) { httpd_req_t r{q, ip, ""}; h(&r); return r.body; }
static uint64_t nseq = 1;
static std::string N() { return "&n=" + std::to_string(++nseq); }

int main() {
  printf("1. the 5-second rule (B2)\n");
  fresh(); T(1); CHECK(lineOffLeft == 3, "no 'Y' ever, no phone: a run is told to stop (every run gets the rule, as before)");
  fresh(); Y(0, 0); sim_ms += 100; T(1); CHECK(lineOffLeft == 0, "fresh 'Y' says started by USB, no phone: NOT stopped");
  sim_ms += 250; Y(0, 0); sim_ms += 250; T(1); CHECK(lineOffLeft == 0, "... still not stopped while the 'Y' keeps coming");
  fresh(); Y(0, 1); sim_ms += 100; T(1); CHECK(lineOffLeft == 3, "fresh 'Y' says started over the link, no phone: stopped");
  fresh(); phoneHere(); Y(0, 1); sim_ms += 100; T(1); CHECK(lineOffLeft == 0, "started over the link, phone in touch: runs");
  sim_ms += 4000; Y(0, 1); T(1); CHECK(lineOffLeft == 0, "... 4.1 s after the phone's last request: still runs");
  sim_ms += 1000; Y(0, 1); T(1); CHECK(lineOffLeft == 3, "... 5.1 s after: stopped (the 5-second rule)");
  fresh(); Y(0, 0); sim_ms += 1200; T(1); CHECK(lineOffLeft == 3, "'Y' older than 1 s (lost or an older car): the rule applies to every run again");
  fresh(); Y(0, 0); sim_ms += 100; T(0); T(2); T(3); CHECK(lineOffLeft == 0, "codes 0/2/3 (not following) never trigger the rule");
  fresh(); T(0, 0x20 | (3 << 1)); CHECK(autoOffLeft == 3, "self-driving started from a phone, no phone: stopped (unchanged)");
  fresh(); phoneHere(); T(0, 0x20 | (3 << 1)); CHECK(autoOffLeft == 0, "... with a phone: runs");

  printf("2. lrun counts runs, why from the 'Y'\n");
  fresh(); uint32_t r0 = lineRuns; phoneHere();
  T(0); T(1); CHECK(lineRuns == r0 + 1, "code 0 -> 1: one run");
  T(1); T(1); CHECK(lineRuns == r0 + 1, "1 -> 1: still one");
  T(3); CHECK(lineRuns == r0 + 1, "1 -> 3 (ended): still one");
  T(1); CHECK(lineRuns == r0 + 2, "3 -> 1: a second run");
  { std::string j = status(5); CHECK(field(j, "lrun") == std::to_string(r0 + 2), "JSON lrun = the count"); }
  Y(5, 1); { std::string j = status(5); CHECK(field(j, "why") == "5" && carLineByLink, "JSON why = the 'Y' reason (5 = line lost)"); }
  Y(0, 0); { std::string j = status(5); CHECK(field(j, "why") == "0" && !carLineByLink, "a later 'Y' 0 clears it"); }
  tells({'Y', 1}); CHECK(carWhy == 0, "a 2-byte 'Y' is ignored");
  tells({'T', 1, 2, 3, 4, 5, 6, 7, 8}); CHECK(carMm == 300, "an 8-byte write is ignored (the 7-byte report is unchanged)");

  printf("3. drv: another phone is driving (C6)\n");
  fresh(); phoneHere(); onCarAsks();
  std::string a = req(onDrive, "a=90&s=20&r=0&h=" + std::to_string(haltGen) + N(), 11);
  CHECK(field(a, "deny") == "0" && field(a, "drv") == "0", "phone A drives: its own answer says drv 0");
  CHECK(field(status(22), "drv") == "1", "phone B's status: drv 1");
  sim_ms += 450; CHECK(field(status(22), "drv") == "0", "0.45 s after A's last go: drv 0");

  printf("4. a stop of one mode cancels the other's waiting start (B1)\n");
  fresh(); lineOn(); autoOff(); { std::string c = drain(); CHECK(c.find("L|1") == std::string::npos && c.find("X|0") != std::string::npos, "start follow line waiting, then stop self-driving: L|1 never handed over"); }
  fresh(); autoOn(); lineOff(); { std::string c = drain(); CHECK(c.find("X|1") == std::string::npos && c.find("L|0") != std::string::npos, "start self-driving waiting, then stop follow line: X|1 never handed over"); }
  fresh(); phoneHere(); onCarAsks(); req(onLine, "on=1&h=" + std::to_string(haltGen) + N(), 11); req(onAuto, "on=0" + N(), 11);
  { std::string c = drain(); CHECK(c.find("L|1") == std::string::npos, "over HTTP: /l?on=1 then /x?on=0: no L|1 handed over"); }
  fresh(); phoneHere(); onCarAsks(); req(onAuto, "on=1&h=" + std::to_string(haltGen) + N(), 11); req(onLine, "on=0" + N(), 11);
  { std::string c = drain(); CHECK(c.find("X|1") == std::string::npos, "over HTTP: /x?on=1 then /l?on=0: no X|1 handed over"); }
  fresh(); phoneHere(); onCarAsks(); req(onLine, "on=1&h=" + std::to_string(haltGen) + N(), 11); req(onStop, "x=1" + N(), 22);
  { std::string c = drain(); CHECK(c.find("L|1") == std::string::npos && c.find("M|90|0|0") != std::string::npos, "red STOP from another phone cancels a waiting L|1"); }
  fresh(); phoneHere(); onCarAsks(); { std::string j = req(onLine, "on=1&h=" + std::to_string(haltGen) + N(), 11); std::string c = drain();
    CHECK(field(j, "deny") == "0" && c == "L|1 ", "a fresh /l?on=1 is handed over once as L|1"); }
  fresh(); phoneHere(); onCarAsks(); req(onLine, "on=1&h=" + std::to_string(haltGen) + N(), 11); sim_ms += 700;
  CHECK(drain().empty(), "an /l?on=1 older than 0.6 s is never handed over");

  printf("5. JSON: \"boot\" (R11) and the buffer\n");
  fresh(); bootId = 123456789; { std::string j = status(5); CHECK(field(j, "boot") == "123456789", "JSON has \"boot\" (the module's per-start number)");
    CHECK(j.size() > 0 && j.back() == '}', "JSON is complete"); }
  // the longest possible answer: every number at its widest
  carMm = 65535; carMv = 65535; carBrake = 1; carAuto = 7; carAvoid = -1; carTrim = -128; photoCount = 4294967295u; photoFails = 4294967295u;
  haltGen = 4294967295u; carLine = 3; carWhy = 255; lineRuns = 4294967295u; bootId = 999999999; carSeen = true; carSeenMs = sim_ms - 2147483648u; photoWanted = true;
  { std::string j = status(5); size_t worst = j.size() + 1;   // +1: on the ESP32 "age" (a 32-bit long) can print as -2147483648, one wider
    printf("  longest JSON: %zu characters (buffer 352, last byte for the 0)\n", worst);
    CHECK(worst < 352 && j.back() == '}', "the longest JSON fits the 352-byte buffer"); }
  printf("\n%d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
