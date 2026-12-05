/*
 * Kids' showcase for the Hiwonder AI module (ESP32-S3, WonderLLM board).
 * Fully offline: Wi-Fi and Bluetooth are never switched on.
 *
 * Modes (press the side button to switch):
 *   1. MAGIC MIRROR  - live camera; tap the screen to change filter
 *   2. MUSIC PAINT   - draw with your finger; pitch follows your finger
 *   3. SHOUT METER   - the face grows and changes colour with loudness
 *
 * Pin map read out of the original Hiwonder firmware:
 *   LCD ST7789 (SPI3): MOSI 47, SCLK 21, CS 2, DC 1, BL 14, 320x240 landscape
 *   I2C (SDA 4, SCL 5): touch FT6336 @0x38, codec ES8311 @0x18, camera GC2145
 *   Camera: XCLK 15, VSYNC 6, HREF 7, PCLK 13, D0..D7 = 11,9,8,10,12,18,17,16
 *   Audio I2S: MCLK 45, BCLK 39, WS 41, DOUT 42, DIN 40, amplifier enable 46
 *   Buttons: GPIO 0 and GPIO 43
 */
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "esp_camera.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

// ---------- pins ----------
#define LCD_MOSI 47
#define LCD_SCLK 21
#define LCD_CS 2
#define LCD_DC 1
#define LCD_BL 14
#define I2C_SDA 4
#define I2C_SCL 5
#define BTN_A 0
#define BTN_B 43
#define PA_EN 46
#define W 320
#define H 240

// ---------- display ----------
static esp_lcd_panel_handle_t panel;
static uint16_t *fb;           // full frame in PSRAM, bytes in LCD order (big-endian)
static uint16_t *bounce;       // small DMA-capable buffer in internal RAM
static const int CHUNK = 20;   // lines per transfer
static SemaphoreHandle_t lcdDone;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  return (c >> 8) | (c << 8);  // swap to LCD byte order
}

static bool IRAM_ATTR onLcdDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(lcdDone, &woke);
  return woke == pdTRUE;
}

// Push a full 320x240 buffer (LCD byte order) to the screen; optional per-pixel filter.
typedef uint16_t (*PixFn)(uint16_t, int, int);
static void pushFrame(const uint16_t *src, PixFn fn = nullptr) {
  for (int y = 0; y < H; y += CHUNK) {
    const uint16_t *s = src + y * W;
    if (fn) {
      for (int i = 0; i < W * CHUNK; i++) bounce[i] = fn(s[i], i % W, y + i / W);
    } else {
      memcpy(bounce, s, W * CHUNK * 2);
    }
    esp_lcd_panel_draw_bitmap(panel, 0, y, W, y + CHUNK, bounce);
    xSemaphoreTake(lcdDone, portMAX_DELAY);
  }
}

static void lcdInit() {
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, LOW);
  lcdDone = xSemaphoreCreateBinary();
  spi_bus_config_t bus = {};
  bus.mosi_io_num = LCD_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = LCD_SCLK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = W * CHUNK * 2 + 64;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));

  esp_lcd_panel_io_handle_t io;
  esp_lcd_panel_io_spi_config_t ioc = {};
  ioc.cs_gpio_num = (gpio_num_t)LCD_CS;
  ioc.dc_gpio_num = (gpio_num_t)LCD_DC;
  ioc.spi_mode = 0;
  ioc.pclk_hz = 40 * 1000 * 1000;
  ioc.trans_queue_depth = 10;
  ioc.lcd_cmd_bits = 8;
  ioc.lcd_param_bits = 8;
  ioc.on_color_trans_done = onLcdDone;
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &ioc, &io));

  esp_lcd_panel_dev_config_t pc = {};
  pc.reset_gpio_num = GPIO_NUM_NC;
  pc.bits_per_pixel = 16;
  ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &pc, &panel));
  esp_lcd_panel_reset(panel);
  esp_lcd_panel_init(panel);
  esp_lcd_panel_invert_color(panel, true);
  esp_lcd_panel_swap_xy(panel, true);
  esp_lcd_panel_mirror(panel, true, false);
  esp_lcd_panel_disp_on_off(panel, true);

  fb = (uint16_t *)heap_caps_malloc(W * H * 2, MALLOC_CAP_SPIRAM);
  bounce = (uint16_t *)heap_caps_malloc(W * CHUNK * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  memset(fb, 0, W * H * 2);
  pushFrame(fb);
  digitalWrite(LCD_BL, HIGH);
}

// ---------- tiny drawing helpers ----------
static void fillRect(int x, int y, int w, int h, uint16_t c) {
  for (int j = max(0, y); j < min(H, y + h); j++)
    for (int i = max(0, x); i < min(W, x + w); i++) fb[j * W + i] = c;
}
static void fillCircle(int cx, int cy, int r, uint16_t c) {
  for (int j = -r; j <= r; j++)
    for (int i = -r; i <= r; i++)
      if (i * i + j * j <= r * r) {
        int x = cx + i, y = cy + j;
        if (x >= 0 && x < W && y >= 0 && y < H) fb[y * W + x] = c;
      }
}

// 5x7 font: A-Z, 0-9, space, '!'
static const uint8_t FONT[][5] = {
  {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
  {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},
  {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
  {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},
  {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
  {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
  {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
  {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
  {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
  {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
  {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00}};
static int glyph(char ch) {
  if (ch >= 'A' && ch <= 'Z') return ch - 'A';
  if (ch >= '0' && ch <= '9') return 26 + ch - '0';
  if (ch == '!') return 37;
  return 36;
}
static void text(const char *s, int x, int y, int sc, uint16_t c) {
  for (; *s; s++, x += 6 * sc) {
    const uint8_t *g = FONT[glyph(*s)];
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row)) fillRect(x + col * sc, y + row * sc, sc, sc, c);
  }
}
static void textCentered(const char *s, int y, int sc, uint16_t c) {
  text(s, (W - (int)strlen(s) * 6 * sc) / 2, y, sc, c);
}
static uint16_t rainbow(uint8_t h) {  // h: 0..255 around the colour wheel
  uint8_t r, g, b, seg = h / 43, f = (h % 43) * 6;
  switch (seg) {
    case 0: r = 255; g = f; b = 0; break;
    case 1: r = 255 - f; g = 255; b = 0; break;
    case 2: r = 0; g = 255; b = f; break;
    case 3: r = 0; g = 255 - f; b = 255; break;
    case 4: r = f; g = 0; b = 255; break;
    default: r = 255; g = 0; b = 255 - f; break;
  }
  return rgb(r, g, b);
}

// ---------- touch (FT6336) ----------
static bool readTouch(int &x, int &y) {
  Wire.beginTransmission(0x38);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x38, 5) != 5) return false;
  uint8_t n = Wire.read() & 0x0F, xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
  if (n == 0 || n > 2) return false;
  int rx = ((xh & 0x0F) << 8) | xl, ry = ((yh & 0x0F) << 8) | yl;  // native portrait 240x320
  x = W - 1 - ry;                                                  // same swap+mirror as the original firmware
  y = rx;
  x = constrain(x, 0, W - 1);
  y = constrain(y, 0, H - 1);
  return true;
}

// ---------- audio (ES8311 + I2S) ----------
static I2SClass i2s;
static volatile int toneHz = 0, toneMs = 0;  // request a beep
static volatile int holdHz = 0;              // continuous tone while > 0
static volatile int micLevel = 0;            // 0..~3000

static void es(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
static bool codecInit() {
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission() != 0) return false;
  es(0x00, 0x1F); delay(20); es(0x00, 0x00);  // reset
  es(0x00, 0x80);                             // power on, slave mode
  es(0x01, 0x3F);                             // clocks on, MCLK from pin
  es(0x02, 0x00);                             // MCLK = 256*fs, no pre-divide
  es(0x05, 0x00);
  es(0x03, 0x10); es(0x04, 0x10);             // ADC/DAC oversampling
  es(0x07, 0x00); es(0x08, 0xFF);             // LRCK = MCLK/256
  es(0x06, 0x03);                             // BCLK = MCLK/4
  es(0x09, 0x0C); es(0x0A, 0x0C);             // 16-bit I2S, DAC and ADC
  es(0x0D, 0x01); es(0x0E, 0x02);             // power up analog, PGA, ADC
  es(0x12, 0x00); es(0x13, 0x10);             // DAC on, headphone drive
  es(0x1C, 0x6A); es(0x37, 0x08);             // ADC equalizer bypass, DAC ramp
  es(0x14, 0x1A);                             // analog mic, PGA +30 dB
  es(0x16, 0x03);                             // ADC digital gain
  es(0x17, 0xC8);                             // ADC volume
  es(0x32, 0xB0);                             // DAC volume (a bit below max)
  return true;
}

static void audioTask(void *) {
  const int N = 256;
  static int16_t out[N * 2], in[N * 2];
  float phase = 0;
  int remaining = 0;  // samples left in a beep
  int beepHz = 0;
  for (;;) {
    if (toneMs > 0) {
      beepHz = toneHz;
      remaining = 16 * toneMs;
      toneMs = 0;
    }
    int hz = remaining > 0 ? beepHz : holdHz;
    for (int i = 0; i < N; i++) {
      int16_t v = 0;
      if (hz > 0) {
        phase += hz / 16000.0f;
        if (phase >= 1) phase -= 1;
        v = (phase < 0.5f ? 1 : -1) * 3500;  // soft square wave
        if (remaining > 0) remaining--;
      }
      out[2 * i] = out[2 * i + 1] = v;
    }
    i2s.write((uint8_t *)out, sizeof(out));
    size_t got = i2s.readBytes((char *)in, sizeof(in));
    long sum = 0;
    int n = got / 4;
    for (int i = 0; i < n; i++) sum += abs(in[2 * i]);
    if (n) micLevel = (micLevel * 3 + sum / n) / 4;
  }
}
static void beep(int hz, int ms) {
  toneHz = hz;
  toneMs = ms;
}

// ---------- camera ----------
static bool camOk = false;
static bool cameraInit() {
  camera_config_t c = {};
  c.pin_pwdn = -1; c.pin_reset = -1; c.pin_xclk = 15;
  c.pin_sccb_sda = -1; c.pin_sccb_scl = -1; c.sccb_i2c_port = 0;  // share Wire's bus
  c.pin_d7 = 16; c.pin_d6 = 17; c.pin_d5 = 18; c.pin_d4 = 12;
  c.pin_d3 = 10; c.pin_d2 = 8; c.pin_d1 = 9; c.pin_d0 = 11;
  c.pin_vsync = 6; c.pin_href = 7; c.pin_pclk = 13;
  c.xclk_freq_hz = 8000000;
  c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_RGB565;
  c.frame_size = FRAMESIZE_QVGA;  // 320x240, exactly the screen
  c.fb_count = 2;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (esp_camera_init(&c) != ESP_OK) return false;
  sensor_t *s = esp_camera_sensor_get();
  if (s) s->set_hmirror(s, 1);
  return true;
}

// filters work on LCD-order pixels
static inline void unpack(uint16_t p, int &r, int &g, int &b) {
  uint16_t v = (p >> 8) | (p << 8);
  r = (v >> 8) & 0xF8; g = (v >> 3) & 0xFC; b = (v << 3) & 0xF8;
}
static uint16_t fXray(uint16_t p, int, int) { return ~p; }
static uint16_t fRainbow(uint16_t p, int x, int y) {
  int r, g, b; unpack(p, r, g, b);
  return rainbow((uint8_t)((r + g + b) / 3));
}
static uint16_t fPencil(uint16_t p, int, int) {
  int r, g, b; unpack(p, r, g, b);
  int l = (r * 3 + g * 6 + b) / 10;
  l = l > 110 ? 255 : (l > 60 ? 150 : 30);
  return rgb(l, l, l);
}
static uint16_t fComic(uint16_t p, int, int) {
  int r, g, b; unpack(p, r, g, b);
  return rgb(r & 0xC0 ? (r | 0x3F) : 0, g & 0xC0 ? (g | 0x3F) : 0, b & 0xC0 ? (b | 0x3F) : 0);
}
static const PixFn FILTERS[] = {nullptr, fXray, fRainbow, fPencil, fComic};
static const char *FILTER_NAMES[] = {"NORMAL", "X RAY", "RAINBOW", "PENCIL", "COMIC"};
static int filter = 0;
static uint32_t filterLabelUntil = 0;

// ---------- modes ----------
enum { MIRROR, PAINT, SHOUT, NMODES };
static int mode = MIRROR;
static const char *MODE_NAMES[] = {"MAGIC MIRROR", "MUSIC PAINT", "SHOUT METER"};

static void splash() {
  fillRect(0, 0, W, H, rgb(10, 10, 40));
  textCentered(MODE_NAMES[mode], 90, 4, rainbow(mode * 85));
  const char *hint[] = {"TAP TO CHANGE FILTER", "DRAW WITH YOUR FINGER", "MAKE SOME NOISE!"};
  textCentered(hint[mode], 150, 2, rgb(255, 255, 255));
  pushFrame(fb);
  beep(523 + mode * 130, 120);
  delay(1200);
  if (mode == PAINT) {
    fillRect(0, 0, W, H, rgb(255, 255, 255));
    fillRect(W - 40, 0, 40, 40, rgb(230, 40, 40));
    text("X", W - 26, 12, 3, rgb(255, 255, 255));
    pushFrame(fb);
  }
}

static void runMirror(bool tapped) {
  if (!camOk) {
    fillRect(0, 0, W, H, rgb(60, 0, 0));
    textCentered("NO CAMERA", 110, 3, rgb(255, 255, 255));
    pushFrame(fb);
    delay(200);
    return;
  }
  if (tapped) {
    filter = (filter + 1) % 5;
    filterLabelUntil = millis() + 1200;
    beep(880, 60);
  }
  camera_fb_t *f = esp_camera_fb_get();
  if (!f) return;
  if (f->width == W && f->height == H) {
    if (millis() < filterLabelUntil) {
      memcpy(fb, f->buf, W * H * 2);
      esp_camera_fb_return(f);
      // apply filter into fb, then draw the label on top
      PixFn fn = FILTERS[filter];
      if (fn) for (int i = 0; i < W * H; i++) fb[i] = fn(fb[i], i % W, i / W);
      fillRect(0, 196, W, 44, rgb(0, 0, 0));
      textCentered(FILTER_NAMES[filter], 204, 4, rainbow(filter * 50));
      pushFrame(fb);
      return;
    }
    pushFrame((uint16_t *)f->buf, FILTERS[filter]);
  }
  esp_camera_fb_return(f);
}

static int lastX = -1, lastY = -1;
static uint8_t hue = 0;
static void runPaint(bool touching, int x, int y) {
  if (!touching) {
    lastX = -1;
    holdHz = 0;
    return;
  }
  if (x >= W - 40 && y < 40) {  // clear button
    holdHz = 0;
    beep(220, 150);
    fillRect(0, 0, W, H, rgb(255, 255, 255));
    fillRect(W - 40, 0, 40, 40, rgb(230, 40, 40));
    text("X", W - 26, 12, 3, rgb(255, 255, 255));
    pushFrame(fb);
    delay(250);
    return;
  }
  uint16_t c = rainbow(hue);
  hue += 3;
  if (lastX < 0) { lastX = x; lastY = y; }
  int steps = max(abs(x - lastX), abs(y - lastY)) / 3 + 1;
  for (int i = 0; i <= steps; i++)
    fillCircle(lastX + (x - lastX) * i / steps, lastY + (y - lastY) * i / steps, 7, c);
  lastX = x; lastY = y;
  holdHz = 200 + (H - y) * 4;  // higher on the screen = higher note
  pushFrame(fb);
}

static int history[W / 4];
static void runShout() {
  int lvl = constrain(micLevel / 8, 0, 100);  // 0..100
  memmove(history, history + 1, sizeof(history) - sizeof(int));
  history[W / 4 - 1] = lvl;
  uint16_t bg = lvl < 35 ? rgb(20, 120, 40) : (lvl < 70 ? rgb(200, 160, 0) : rgb(200, 30, 30));
  fillRect(0, 0, W, H, bg);
  for (int i = 0; i < W / 4; i++) fillRect(i * 4, H - history[i] * 60 / 100, 3, history[i] * 60 / 100, rgb(255, 255, 255));
  int r = 30 + lvl * 6 / 10;
  int cx = W / 2, cy = 95;
  fillCircle(cx, cy, r, rgb(255, 220, 60));
  fillCircle(cx - r / 3, cy - r / 4, max(3, r / 8), rgb(0, 0, 0));
  fillCircle(cx + r / 3, cy - r / 4, max(3, r / 8), rgb(0, 0, 0));
  int mouth = 3 + lvl * r / 140;
  fillRect(cx - r / 3, cy + r / 4, 2 * r / 3, mouth, rgb(120, 0, 0));
  text(lvl > 80 ? "WOW LOUD!" : (lvl > 40 ? "LOUDER!" : "SHHH"), 8, 8, 3, rgb(255, 255, 255));
  pushFrame(fb);
}

// ---------- main ----------
static bool lastBtn = false;
static bool wasTouching = false;

void setup() {
  Serial.begin(115200);
  pinMode(BTN_A, INPUT_PULLUP);
  pinMode(BTN_B, INPUT_PULLUP);
  pinMode(PA_EN, OUTPUT);
  digitalWrite(PA_EN, LOW);

  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  lcdInit();
  fillRect(0, 0, W, H, rgb(0, 0, 0));
  textCentered("HELLO!", 100, 5, rgb(255, 200, 0));
  pushFrame(fb);

  bool codecOk = codecInit();
  i2s.setPins(39, 41, 42, 40, 45);  // BCLK, WS, DOUT, DIN, MCLK
  bool i2sOk = i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  digitalWrite(PA_EN, HIGH);
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0);

  camOk = cameraInit();
  Serial.printf("DEMO codec=%d i2s=%d camera=%d psram=%u\n", codecOk, i2sOk, camOk, (unsigned)ESP.getPsramSize());
  beep(660, 100);
  delay(150);
  beep(990, 150);
  delay(600);
  splash();
}

void loop() {
  bool btn = digitalRead(BTN_A) == LOW || digitalRead(BTN_B) == LOW;
  if (btn && !lastBtn) {
    mode = (mode + 1) % NMODES;
    holdHz = 0;
    splash();
  }
  lastBtn = btn;

  int x = 0, y = 0;
  bool touching = readTouch(x, y);
  bool tapped = touching && !wasTouching;
  wasTouching = touching;

  static uint32_t lastLog = 0;
  if (millis() - lastLog > 1000) {
    lastLog = millis();
    Serial.printf("DEMO mode=%d touch=%d x=%d y=%d mic=%d\n", mode, touching, x, y, (int)micLevel);
  }

  switch (mode) {
    case MIRROR: runMirror(tapped); break;
    case PAINT: runPaint(touching, x, y); break;
    case SHOUT: runShout(); delay(30); break;
  }
}
