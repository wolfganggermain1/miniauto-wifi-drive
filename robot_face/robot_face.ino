/*
 * Robot face for the Hiwonder AI module (ESP32-S3, WonderLLM board).
 * - Shows animated cartoon eyes that blink and look around.
 * - The camera is OFF except for the moment a photo is taken.
 * - The microphone is never used. Wi-Fi and Bluetooth are never switched on.
 *
 * Commands over USB (115200 baud, one per line):
 *   LOOK L | LOOK R | LOOK U | LOOK D | LOOK C   point the eyes
 *   PHOTO                                       take one photo; replies "JPEG <bytes>\n" then the JPEG
 *   PING                                        replies "PONG"
 * The side button also takes a photo (shown on screen only).
 */
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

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
static uint16_t *fb;
static uint16_t *bounce;
static const int CHUNK = 20;
static SemaphoreHandle_t lcdDone;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  return (c >> 8) | (c << 8);
}
static bool IRAM_ATTR onLcdDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(lcdDone, &woke);
  return woke == pdTRUE;
}
static void pushFrame() {
  for (int y = 0; y < H; y += CHUNK) {
    memcpy(bounce, fb + y * W, W * CHUNK * 2);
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
  pushFrame();
  digitalWrite(LCD_BL, HIGH);
}
static void fillRect(int x, int y, int w, int h, uint16_t c) {
  for (int j = max(0, y); j < min(H, y + h); j++)
    for (int i = max(0, x); i < min(W, x + w); i++) fb[j * W + i] = c;
}
static void fillEllipse(int cx, int cy, int rx, int ry, uint16_t c) {
  if (rx <= 0 || ry <= 0) return;
  for (int j = -ry; j <= ry; j++) {
    int half = rx * sqrtf(1.0f - (float)(j * j) / (ry * ry));
    int y = cy + j;
    if (y < 0 || y >= H) continue;
    for (int x = max(0, cx - half); x <= min(W - 1, cx + half); x++) fb[y * W + x] = c;
  }
}

// ---------- sound (speaker only, microphone never read) ----------
static I2SClass i2s;
static bool soundOk = false;
static void es(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
static void soundInit() {
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission() != 0) return;
  es(0x00, 0x1F); delay(20); es(0x00, 0x00);
  es(0x00, 0x80); es(0x01, 0x3F); es(0x02, 0x00); es(0x05, 0x00);
  es(0x03, 0x10); es(0x04, 0x10); es(0x07, 0x00); es(0x08, 0xFF);
  es(0x06, 0x03); es(0x09, 0x0C); es(0x0A, 0x0C);
  es(0x0D, 0x01); es(0x0E, 0x02); es(0x12, 0x00); es(0x13, 0x10);
  es(0x1C, 0x6A); es(0x37, 0x08); es(0x32, 0xB0);
  es(0x0E, 0x6A);  // switch the microphone/ADC path off
  i2s.setPins(39, 41, 42, -1, 45);  // BCLK, WS, DOUT, no DIN (no microphone), MCLK
  soundOk = i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  digitalWrite(PA_EN, HIGH);
}
static void beep(int hz, int ms) {
  if (!soundOk) return;
  static int16_t buf[512];
  int total = 16 * ms, done = 0;
  float phase = 0;
  while (done < total) {
    int n = min(256, total - done);
    for (int i = 0; i < n; i++) {
      phase += hz / 16000.0f;
      if (phase >= 1) phase -= 1;
      buf[2 * i] = buf[2 * i + 1] = phase < 0.5f ? 3000 : -3000;
    }
    i2s.write((uint8_t *)buf, n * 4);
    done += n;
  }
}

// ---------- camera: switched on only while taking a photo ----------
static bool cameraOn() {
  camera_config_t c = {};
  c.pin_pwdn = -1; c.pin_reset = -1; c.pin_xclk = 15;
  c.pin_sccb_sda = -1; c.pin_sccb_scl = -1; c.sccb_i2c_port = 0;
  c.pin_d7 = 16; c.pin_d6 = 17; c.pin_d5 = 18; c.pin_d4 = 12;
  c.pin_d3 = 10; c.pin_d2 = 8; c.pin_d1 = 9; c.pin_d0 = 11;
  c.pin_vsync = 6; c.pin_href = 7; c.pin_pclk = 13;
  c.xclk_freq_hz = 8000000;
  c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_RGB565;
  c.frame_size = FRAMESIZE_QVGA;
  c.fb_count = 1;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (esp_camera_init(&c) != ESP_OK) return false;
  sensor_t *s = esp_camera_sensor_get();
  if (s) s->set_hmirror(s, 1);
  return true;
}

static void takePhoto(bool sendToMac) {
  fillRect(0, 0, W, H, rgb(255, 255, 255));  // flash
  pushFrame();
  beep(1500, 40);
  beep(900, 60);
  if (!cameraOn()) {
    if (sendToMac) Serial.println("ERROR camera");
    return;
  }
  camera_fb_t *f = nullptr;
  for (int i = 0; i < 6; i++) {  // let auto-exposure settle
    if (f) esp_camera_fb_return(f);
    f = esp_camera_fb_get();
  }
  if (!f) {
    esp_camera_deinit();
    if (sendToMac) Serial.println("ERROR capture");
    return;
  }
  if (f->width == W && f->height == H) {
    memcpy(fb, f->buf, W * H * 2);
    pushFrame();
  }
  if (sendToMac) {
    uint8_t *jpg = nullptr;
    size_t len = 0;
    if (frame2jpg(f, 85, &jpg, &len)) {
      Serial.printf("JPEG %u\n", (unsigned)len);
      Serial.write(jpg, len);
      Serial.flush();
      free(jpg);
    } else {
      Serial.println("ERROR jpeg");
    }
  }
  esp_camera_fb_return(f);
  esp_camera_deinit();  // camera off again
  delay(2500);          // keep the photo on screen for a moment
}

// ---------- eyes ----------
static float lookX = 0, lookY = 0, targetX = 0, targetY = 0;
static uint32_t nextBlink = 0, nextWander = 0, lastCommand = 0;
static float blink = 1;  // 1 = open, 0 = closed
static int blinkDir = 0;

static void drawEyes() {
  fillRect(0, 0, W, H, rgb(12, 18, 40));
  const int ex[2] = {100, 220};
  int ry = max(2, (int)(62 * blink));
  for (int e = 0; e < 2; e++) {
    int cx = ex[e], cy = 115;
    fillEllipse(cx, cy, 52, ry, rgb(255, 255, 255));
    if (blink > 0.35f) {
      int px = cx + (int)(lookX * 24), py = cy + (int)(lookY * 26 * blink);
      fillEllipse(px, py, 24, (int)(24 * blink), rgb(30, 110, 220));
      fillEllipse(px, py, 13, (int)(13 * blink), rgb(0, 0, 0));
      fillEllipse(px + 7, py - 8, 5, max(1, (int)(5 * blink)), rgb(255, 255, 255));
    }
  }
  pushFrame();
}

static void updateEyes() {
  uint32_t now = millis();
  if (now > nextBlink && blinkDir == 0) blinkDir = -1;
  if (blinkDir) {
    blink += blinkDir * 0.25f;
    if (blink <= 0) { blink = 0; blinkDir = 1; }
    if (blink >= 1) { blink = 1; blinkDir = 0; nextBlink = now + 2000 + random(3000); }
  }
  if (now - lastCommand > 4000 && now > nextWander) {  // idle: look around on its own
    targetX = random(-10, 11) / 10.0f;
    targetY = random(-6, 7) / 10.0f;
    nextWander = now + 1500 + random(2500);
  }
  lookX += (targetX - lookX) * 0.3f;
  lookY += (targetY - lookY) * 0.3f;
  drawEyes();
}

// ---------- commands ----------
static String line;
static void handle(String cmd) {
  cmd.trim();
  if (cmd == "PING") {
    Serial.println("PONG");
  } else if (cmd.startsWith("LOOK ")) {
    char d = cmd.charAt(5);
    targetX = d == 'L' ? -1 : (d == 'R' ? 1 : 0);
    targetY = d == 'U' ? -0.8f : (d == 'D' ? 0.8f : 0);
    lastCommand = millis();
    Serial.println("OK LOOK");
  } else if (cmd == "PHOTO") {
    takePhoto(true);
  }
}

static bool lastBtn = false;
static bool wasTouching = false;
static bool touched() {
  Wire.beginTransmission(0x38);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x38, 1) != 1) return false;
  uint8_t n = Wire.read() & 0x0F;
  return n > 0 && n <= 2;
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_A, INPUT_PULLUP);
  pinMode(BTN_B, INPUT_PULLUP);
  pinMode(PA_EN, OUTPUT);
  digitalWrite(PA_EN, LOW);
  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  lcdInit();
  soundInit();
  randomSeed(esp_random());
  beep(660, 80);
  beep(990, 120);
  Serial.println("FACE READY");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { handle(line); line = ""; }
    else if (c != '\r' && line.length() < 32) line += c;
  }
  bool btn = digitalRead(BTN_A) == LOW || digitalRead(BTN_B) == LOW;
  if (btn && !lastBtn) takePhoto(false);
  lastBtn = btn;

  bool t = touched();
  if (t && !wasTouching) {  // tap the screen: blink and giggle
    blinkDir = -1;
    beep(1200, 40);
    beep(1500, 40);
  }
  wasTouching = t;

  updateEyes();
  delay(15);
}
