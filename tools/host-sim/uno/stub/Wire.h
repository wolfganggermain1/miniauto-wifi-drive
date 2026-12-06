#pragma once
#include <Arduino.h>
#include <vector>
// Simulated bus: 0x77 ultrasonic, 0x55 Wi-Fi module, 0x78 line sensor. Bus time is added to the clock.
extern bool sim_line_present, sim_link_present, sim_us_present;
extern uint8_t sim_line_bits; extern uint16_t sim_dist; extern std::string sim_link_cmd;
extern uint8_t sim_report[8]; extern int sim_report_n; extern int sim_pass_transfers, sim_pass_line; extern uint32_t sim_pass_bus_us;
extern long sim_line_reads; extern int sim_line_fail_every; extern long sim_line_tries; extern uint8_t sim_y[3]; extern int sim_y_n; extern long sim_y_writes;
extern int sim_y_fail_next; extern long sim_y_failed, sim_y_zero;   // review 2 (R6/R16): the next N 'Y' writes are refused (NACK)
struct WireT {
  uint8_t addr = 0; std::vector<uint8_t> tx, rx; size_t rp = 0;
  void begin() {}
  void setWireTimeout(uint32_t, bool) {}
  void beginTransmission(uint8_t a) { addr = a; tx.clear(); }
  size_t write(uint8_t b) { tx.push_back(b); return 1; }
  bool present(uint8_t a) { return (a == 0x77 && sim_us_present) || (a == 0x55 && sim_link_present) || (a == 0x78 && sim_line_present); }
  void cost(unsigned bytes) { uint32_t t = 30 + bytes * 90; sim_us += t; sim_pass_bus_us += t; sim_pass_transfers++; }
  uint8_t reg77 = 0;
  uint8_t endTransmission() {
    if (addr == 0x78) sim_pass_line++;
    if (!present(addr)) { cost(1); return 2; }
    if (addr == 0x55 && tx.size() && tx[0] == 'Y' && sim_y_fail_next > 0) { sim_y_fail_next--; sim_y_failed++; cost(1); return 2; }   // review 2: a refused 'Y'
    cost(1 + tx.size());
    if (addr == 0x77 && tx.size()) reg77 = tx[0];
    if (addr == 0x55 && tx.size() && tx[0] == 'Y') { sim_y_n = tx.size() > 3 ? 3 : tx.size(); memcpy(sim_y, tx.data(), sim_y_n); sim_y_writes++; if (sim_y_n == 3 && !sim_y[1] && !sim_y[2]) sim_y_zero++; }
    else if (addr == 0x55) { sim_report_n = tx.size() > 8 ? 8 : tx.size(); memcpy(sim_report, tx.data(), sim_report_n); }
    return 0;
  }
  template <class A, class B> uint8_t requestFrom(A a, B n) {
    rx.clear(); rp = 0;
    if ((uint8_t)a == 0x78) sim_pass_line++;
    if (!present((uint8_t)a)) { cost(1); return 0; }
    if ((uint8_t)a == 0x77) { rx.push_back(sim_dist & 0xff); rx.push_back(sim_dist >> 8); }
    else if ((uint8_t)a == 0x78) { sim_line_tries++; if (sim_line_fail_every && sim_line_tries % sim_line_fail_every == 0) { cost(1); return 0; } rx.push_back(sim_line_bits | 0xF0); sim_line_reads++; }   // high bits set on purpose: the sketch must mask them
    else { rx.assign(18, 0xFF); if (sim_link_cmd.size()) { rx[1] = '$'; memcpy(&rx[2], sim_link_cmd.data(), sim_link_cmd.size()); rx[2 + sim_link_cmd.size()] = '$'; sim_link_cmd.clear(); } }
    rx.resize((size_t)n);
    cost(1 + rx.size());
    return rx.size();
  }
  int available() { return rx.size() - rp; }
  int read() { return rp < rx.size() ? rx[rp++] : -1; }
};
extern WireT Wire;
