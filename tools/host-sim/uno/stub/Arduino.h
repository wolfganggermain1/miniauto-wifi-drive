#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
typedef uint16_t u16;
typedef bool boolean;
class __FlashStringHelper;
#define F(x) (reinterpret_cast<const __FlashStringHelper *>(x))
#define PI 3.14159265358979
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
#define HEX 16
#define A0 14
#define A3 17
#define constrain(x,lo,hi) ((x)<(lo)?(lo):((x)>(hi)?(hi):(x)))
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
#define lowByte(w) ((uint8_t)((w)&0xff))
#define highByte(w) ((uint8_t)(((w)>>8)&0xff))
extern uint64_t sim_us;
extern uint8_t SREG; extern uint16_t TCNT1;
inline void cli() {}
inline uint32_t millis() { return (uint32_t)(sim_us / 1000); }
inline uint32_t micros() { return (uint32_t)sim_us; }
inline void delay(uint32_t ms) { sim_us += (uint64_t)ms * 1000; }
extern int sim_pin[20]; extern int sim_adc_a3; extern int sim_last_tone;
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t p, uint8_t v) { sim_pin[p] = v; }
inline int analogRead(uint8_t p) { return p == A3 ? sim_adc_a3 : 123; }
extern int sim_tone_n; extern uint32_t sim_tone_ms[16]; extern unsigned sim_tone_hz[16];
inline void tone(uint8_t, unsigned hz, unsigned long = 0) { sim_last_tone = hz; if (sim_tone_n < 16) { sim_tone_ms[sim_tone_n] = (uint32_t)(sim_us / 1000); sim_tone_hz[sim_tone_n] = hz; } sim_tone_n++; }
inline void noTone(uint8_t) {}
inline long random(long n) { return rand() % n; }
inline void randomSeed(unsigned long) {}
class String {
 public:
  std::string s;
  String() {}
  String(const char *c) : s(c) {}
  String(const std::string &c) : s(c) {}
  int indexOf(char c, int from = 0) const { auto p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  String substring(int a) const { return String(s.substr(a)); }
  String substring(int a, int b) const { return String(s.substr(a, b - a)); }
  unsigned length() const { return s.size(); }
  long toInt() const { return atol(s.c_str()); }
  char charAt(unsigned i) const { return i < s.size() ? s[i] : 0; }
  String &operator+=(char c) { s += c; return *this; }
  String &operator=(const char *c) { s = c; return *this; }
};
class Print {
 public:
  virtual size_t write(uint8_t c) = 0;
  void print(const char *t) { while (*t) write(*t++); }
  void print(const __FlashStringHelper *t) { print(reinterpret_cast<const char *>(t)); }
  void print(char c) { write(c); }
  void num(long v, int base = 10) { char b[24]; snprintf(b, sizeof b, base == 16 ? "%lX" : "%ld", v); print(b); }
  void print(unsigned char v, int base = 10) { num(v, base); }
  void print(int v, int base = 10) { num(v, base); }
  void print(unsigned v, int base = 10) { num(v, base); }
  void print(long v, int base = 10) { num(v, base); }
  void print(unsigned long v, int base = 10) { num(v, base); }
  void println() { write('\r'); write('\n'); }
  template <class T> void println(T v) { print(v); println(); }
};
extern std::string sim_serial_out, sim_serial_in;
class SerialT : public Print {
 public:
  void begin(long) {}
  size_t write(uint8_t c) override { sim_serial_out += (char)c; return 1; }
  int available() { return sim_serial_in.size(); }
  int read() { char c = sim_serial_in[0]; sim_serial_in.erase(0, 1); return (uint8_t)c; }
};
extern SerialT Serial;
