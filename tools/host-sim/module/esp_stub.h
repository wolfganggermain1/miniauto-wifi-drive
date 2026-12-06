// Small stand-ins so the module's decision code builds on a computer (review 2, R16). Values here are test values.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
static uint32_t sim_ms = 100000;
inline uint32_t millis() { return sim_ms; }
#define constrain(x,lo,hi) ((x)<(lo)?(lo):((x)>(hi)?(hi):(x)))
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define I2C_LL_GET_HW(n) (n)
inline void i2c_ll_txfifo_rst(int) {}
struct Wire1T {
  std::vector<uint8_t> in; size_t p = 0; std::vector<uint8_t> answer;
  int available() { return (int)(in.size() - p); }
  int read() { return p < in.size() ? in[p++] : -1; }
  size_t write(const uint8_t *b, size_t n) { answer.assign(b, b + n); return n; }
} Wire1;
#define MAX_SPEED 40
#define MAX_TURN 40
static volatile bool photoWanted = false, photoBusy = false;
static volatile uint32_t photoCount = 0, photoFails = 0;
static float targetX = 0, targetY = 0;
static uint32_t lastCommand = 0;
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
typedef void *httpd_handle_t;
struct httpd_req_t { std::string query; uint32_t ip; std::string body; };
inline esp_err_t httpd_req_get_url_query_str(httpd_req_t *r, char *q, size_t n) { if (r->query.empty() || r->query.size() >= n) return ESP_FAIL; strcpy(q, r->query.c_str()); return ESP_OK; }
inline esp_err_t httpd_query_key_value(const char *q, const char *k, char *v, size_t n) {
  std::string s = std::string("&") + q + "&", key = std::string("&") + k + "=";
  size_t a = s.find(key); if (a == std::string::npos) return ESP_FAIL; a += key.size();
  std::string val = s.substr(a, s.find('&', a) - a); if (val.size() >= n) return ESP_FAIL; strcpy(v, val.c_str()); return ESP_OK; }
inline esp_err_t httpd_resp_set_type(httpd_req_t *, const char *) { return ESP_OK; }
inline esp_err_t httpd_resp_set_hdr(httpd_req_t *, const char *, const char *) { return ESP_OK; }
inline esp_err_t httpd_resp_send(httpd_req_t *r, const char *b, long n) { r->body.assign(b, n); return ESP_OK; }
static uint32_t clientIp(httpd_req_t *r) { return r->ip; }
