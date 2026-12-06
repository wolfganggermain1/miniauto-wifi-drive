/*
 * Robot face + Wi-Fi driving for the Hiwonder AI module (ESP32-S3, WonderLLM board)
 * on the miniAuto car. Everything robot_face.ino does is still here:
 * - Shows animated cartoon eyes that blink and look around.
 * - The camera is OFF except for the moment a photo is taken.
 * - The microphone is never used. Bluetooth is never switched on.
 *
 * Added 5 Dec 2026 (WG asked to drive the car from a phone, no Mac, no USB cable):
 * - The module makes its own Wi-Fi network (name and password in wifi_settings.h).
 *   A phone joins it and opens http://192.168.4.1 for the drive page (page.h).
 * - The module's 5-pin cable carries only the car's sensor bus (I2C). Checked with
 *   link_probe on 5 Dec 2026: GPIO 38 = data, GPIO 48 = clock, shared with the ultrasonic
 *   sensor (0x77); the car's serial reports do NOT reach the module (GPIO 44 is free).
 * - So the module is an I2C device at address 0x55 (the address Hiwonder's own firmware
 *   uses). Module -> car: the car asks it for a waiting command every 50 ms.
 *   Car -> module: the car writes its readings to it four times a second.
 * - The page controls everything the Mac panel did (added 5 Dec 2026, WG asked): driving,
 *   self-driving, avoid brake, sensor light, gripper, a photo from the camera, the wheel
 *   test and the straight-line trim. The eyes look where the car is going.
 * - Tap the screen: as well as the blink and giggle, it shows the Wi-Fi name, password
 *   and page address for 10 seconds (tap again to hide them). WG asked for this.
 * - Safety: a "go" is handed over once, and only while it is fresh (0.15 s). When the
 *   phone stops sending (button released, page closed, Wi-Fi lost) nothing is handed
 *   over and the car's own 500 ms watchdog stops the wheels. Speed is capped by
 *   MAX_SPEED in wifi_settings.h. Nothing waits in a queue: a start or a setting that
 *   could not be handed over within 1.5 s is dropped, so nothing old reaches the car later.
 * - Several phones: the red STOP works from any phone and latches (everyone must let go
 *   and press again). While one phone is holding a button, another phone cannot drive.
 *   Self-driving that was started from a phone stops when no phone has been in touch
 *   for 5 seconds (page closed, out of range, locked) or after this module restarts;
 *   started by hand on the car it runs as before.
 *   (Rules added after the skool review of 5 Dec 2026.)
 * - LINE-FOLLOW (added on the line-follow branch, not yet tried on the car): the page's
 *   "Follow line" button. /l?on=1 hands the car L|1 under the same rules as "start
 *   self-driving" (fresh for 0.6 s only, refused after a STOP, while another phone drives,
 *   or when the car is not answering); /l?on=0 hands it L|0 three times; the red STOP ends
 *   it too. The car reports the state in flag bits 6-7 (JSON "line": 0 off, 1 following,
 *   2 stopped: sensor not found, 3 stopped: line lost). While the car is following and no
 *   phone has been in touch for 5 seconds, it is told to stop.
 *   Review fixes (6 Dec 2026): the car also sends a 3-byte 'Y' write (why follow line stopped,
 *   and whether the run was started over the link): JSON "why" (0 none / on a command, 1 end of
 *   the line, 2 something in the way, 3 battery low, 4 line sensor, 5 line lost, 6 distance sensor
 *   gives nothing, 7 three minutes up, 8 link lost) and "lrun" (follow-line runs seen so far, so
 *   the page can tell a new run from an old code). The 5-second rule now applies only to a run
 *   started over the link (B2; if no 'Y' write has arrived for a second it applies to every run,
 *   as before). "drv":1 = another phone is driving (C6). A stop of either mode also cancels a
 *   waiting start of the other (B1). MON 1 shows line= and why= (B15).
 *   Review 2 (6 Dec 2026): JSON "boot" = a random number chosen at every start of this module,
 *   so the page can tell a restart from many STOP presses (R11).
 *
 * Commands over USB (115200 baud, one per line):
 *   LOOK L | LOOK R | LOOK U | LOOK D | LOOK C   point the eyes
 *   PHOTO                                       take one photo; replies "JPEG <bytes>\n" then the JPEG
 *   PING                                        replies "PONG"
 *   STATUS                                      Wi-Fi and car link state
 *   MON 1 | MON 0                               show / hide every reading the car sends
 *   CAR <command>                               hand one command to the car, e.g. CAR B|8 (not M or W)
 *   DRIVE <angle> <speed> <turn>                one short push, same limits as the phone page
 * The side button also takes a photo (shown on screen only).
 */
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <ESP_I2S.h>
#include "esp_http_server.h"
#include "lwip/sockets.h"
#include "hal/i2c_ll.h"
#include "wifi_settings.h"
#include "page.h"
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

// ---------- text (5x7 dot font, used for the Wi-Fi details card) ----------
// One glyph = 5 columns, bit 0 = top row. Characters ' ' (32) to '~' (126).
static const uint8_t FONT5X7[95 * 5] = {
  0x00,0x00,0x00,0x00,0x00, 0x00,0x00,0x5F,0x00,0x00, 0x00,0x07,0x00,0x07,0x00, 0x14,0x7F,0x14,0x7F,0x14,
  0x24,0x2A,0x7F,0x2A,0x12, 0x23,0x13,0x08,0x64,0x62, 0x36,0x49,0x55,0x22,0x50, 0x00,0x05,0x03,0x00,0x00,
  0x00,0x1C,0x22,0x41,0x00, 0x00,0x41,0x22,0x1C,0x00, 0x08,0x2A,0x1C,0x2A,0x08, 0x08,0x08,0x3E,0x08,0x08,
  0x00,0x50,0x30,0x00,0x00, 0x08,0x08,0x08,0x08,0x08, 0x00,0x60,0x60,0x00,0x00, 0x20,0x10,0x08,0x04,0x02,
  0x3E,0x51,0x49,0x45,0x3E, 0x00,0x42,0x7F,0x40,0x00, 0x42,0x61,0x51,0x49,0x46, 0x21,0x41,0x45,0x4B,0x31,
  0x18,0x14,0x12,0x7F,0x10, 0x27,0x45,0x45,0x45,0x39, 0x3C,0x4A,0x49,0x49,0x30, 0x01,0x71,0x09,0x05,0x03,
  0x36,0x49,0x49,0x49,0x36, 0x06,0x49,0x49,0x29,0x1E, 0x00,0x36,0x36,0x00,0x00, 0x00,0x56,0x36,0x00,0x00,
  0x00,0x08,0x14,0x22,0x41, 0x14,0x14,0x14,0x14,0x14, 0x41,0x22,0x14,0x08,0x00, 0x02,0x01,0x51,0x09,0x06,
  0x32,0x49,0x79,0x41,0x3E, 0x7E,0x11,0x11,0x11,0x7E, 0x7F,0x49,0x49,0x49,0x36, 0x3E,0x41,0x41,0x41,0x22,
  0x7F,0x41,0x41,0x22,0x1C, 0x7F,0x49,0x49,0x49,0x41, 0x7F,0x09,0x09,0x01,0x01, 0x3E,0x41,0x41,0x51,0x32,
  0x7F,0x08,0x08,0x08,0x7F, 0x00,0x41,0x7F,0x41,0x00, 0x20,0x40,0x41,0x3F,0x01, 0x7F,0x08,0x14,0x22,0x41,
  0x7F,0x40,0x40,0x40,0x40, 0x7F,0x02,0x04,0x02,0x7F, 0x7F,0x04,0x08,0x10,0x7F, 0x3E,0x41,0x41,0x41,0x3E,
  0x7F,0x09,0x09,0x09,0x06, 0x3E,0x41,0x51,0x21,0x5E, 0x7F,0x09,0x19,0x29,0x46, 0x46,0x49,0x49,0x49,0x31,
  0x01,0x01,0x7F,0x01,0x01, 0x3F,0x40,0x40,0x40,0x3F, 0x1F,0x20,0x40,0x20,0x1F, 0x7F,0x20,0x18,0x20,0x7F,
  0x63,0x14,0x08,0x14,0x63, 0x03,0x04,0x78,0x04,0x03, 0x61,0x51,0x49,0x45,0x43, 0x00,0x00,0x7F,0x41,0x41,
  0x02,0x04,0x08,0x10,0x20, 0x41,0x41,0x7F,0x00,0x00, 0x04,0x02,0x01,0x02,0x04, 0x40,0x40,0x40,0x40,0x40,
  0x00,0x01,0x02,0x04,0x00, 0x20,0x54,0x54,0x54,0x78, 0x7F,0x48,0x44,0x44,0x38, 0x38,0x44,0x44,0x44,0x20,
  0x38,0x44,0x44,0x48,0x7F, 0x38,0x54,0x54,0x54,0x18, 0x08,0x7E,0x09,0x01,0x02, 0x08,0x14,0x54,0x54,0x3C,
  0x7F,0x08,0x04,0x04,0x78, 0x00,0x44,0x7D,0x40,0x00, 0x20,0x40,0x44,0x3D,0x00, 0x00,0x7F,0x10,0x28,0x44,
  0x00,0x41,0x7F,0x40,0x00, 0x7C,0x04,0x18,0x04,0x78, 0x7C,0x08,0x04,0x04,0x78, 0x38,0x44,0x44,0x44,0x38,
  0x7C,0x14,0x14,0x14,0x08, 0x08,0x14,0x14,0x18,0x7C, 0x7C,0x08,0x04,0x04,0x08, 0x48,0x54,0x54,0x54,0x20,
  0x04,0x3F,0x44,0x40,0x20, 0x3C,0x40,0x40,0x20,0x7C, 0x1C,0x20,0x40,0x20,0x1C, 0x3C,0x40,0x30,0x40,0x3C,
  0x44,0x28,0x10,0x28,0x44, 0x0C,0x50,0x50,0x50,0x3C, 0x44,0x64,0x54,0x4C,0x44, 0x00,0x08,0x36,0x41,0x00,
  0x00,0x00,0x7F,0x00,0x00, 0x00,0x41,0x36,0x08,0x00, 0x08,0x08,0x2A,0x1C,0x08,
};
static void drawText(int x, int y, const char *t, int scale, uint16_t c) {
  for (; *t; t++, x += 6 * scale) {
    uint8_t ch = (uint8_t)*t;
    if (ch < 32 || ch > 126) ch = '?';
    const uint8_t *g = FONT5X7 + (ch - 32) * 5;
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row)) fillRect(x + col * scale, y + row * scale, scale, scale, c);
  }
}
static void drawCentered(int y, const char *t, int scale, uint16_t c) {
  int w = (int)strlen(t) * 6 * scale - scale;
  drawText((W - w) / 2, y, t, scale, c);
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

// A photo asked for from the phone page: loop() takes it and keeps the JPEG here,
// the page then fetches it. photoCount goes up with every good photo, photoFails with every failure.
static volatile bool photoWanted = false, photoBusy = false;
static volatile uint32_t photoCount = 0, photoFails = 0;
static uint8_t *webJpg = nullptr;
static size_t webJpgLen = 0;
static SemaphoreHandle_t jpgLock;

static void takePhoto(bool sendToMac, bool forWeb = false) {
  fillRect(0, 0, W, H, rgb(255, 255, 255));  // flash
  pushFrame();
  beep(1500, 40);
  beep(900, 60);
  if (!cameraOn()) {
    if (sendToMac) Serial.println("ERROR camera");
    if (forWeb) photoFails = photoFails + 1;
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
    if (forWeb) photoFails = photoFails + 1;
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
  if (forWeb) {
    uint8_t *jpg = nullptr;
    size_t len = 0;
    if (frame2jpg(f, 80, &jpg, &len) && xSemaphoreTake(jpgLock, pdMS_TO_TICKS(3000)) == pdTRUE) {
      free(webJpg);
      webJpg = jpg;
      webJpgLen = len;
      xSemaphoreGive(jpgLock);
      photoCount = photoCount + 1;
    } else {
      free(jpg);
      photoFails = photoFails + 1;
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
  uint32_t last = lastCommand;  // written by the web task: read it before millis() so "now - last" cannot wrap
  uint32_t now = millis();
  if (now > nextBlink && blinkDir == 0) blinkDir = -1;
  if (blinkDir) {
    blink += blinkDir * 0.25f;
    if (blink <= 0) { blink = 0; blinkDir = 1; }
    if (blink >= 1) { blink = 1; blinkDir = 0; nextBlink = now + 2000 + random(3000); }
  }
  if (now - last > 4000 && now > nextWander) {  // idle: look around on its own
    targetX = random(-10, 11) / 10.0f;
    targetY = random(-6, 7) / 10.0f;
    nextWander = now + 1500 + random(2500);
  }
  lookX += (targetX - lookX) * 0.3f;
  lookY += (targetY - lookY) * 0.3f;
  drawEyes();
}

// ---------- car link (added 5 Dec 2026) ----------
#define LINK_SDA 38   // I2C data to the car's sensor bus
#define LINK_SCL 48   // I2C clock
#define LINK_ADDR 0x55
#define LINK_LEN 18   // the car always reads this many bytes
#define CMD_MAX 15    // longest command without its '$' marks ("M|359|100|-100" is 14)
static const uint32_t DRIVE_FRESH_MS = 150;     // a "go" older than this is thrown away, never sent late
static const uint32_t SETTING_FRESH_MS = 1500;  // same for a setting that could not be handed over
static const uint32_t START_FRESH_MS = 600;     // and for "start self-driving": shorter than the car takes to switch on
static const uint32_t PHONE_GONE_MS = 5000;     // no request from any phone for this long = no phone is watching

// What is waiting for the car. Everything is "newest wins" with an age limit: there is no
// queue that could fill up, and nothing old can reach the car when it comes back.
// Only stops never expire.
static portMUX_TYPE linkMux = portMUX_INITIALIZER_UNLOCKED;
static char driveCmd[CMD_MAX + 1];  // the newest drive or wheel-test command; handed to the car once
static uint32_t driveAt = 0;
static bool driveWaiting = false, driveIsStop = false;
static uint8_t stopRepeats = 0;     // the red STOP's wheel stop is handed over this many extra times
static uint8_t autoOffLeft = 0;     // "stop self-driving" still to hand over (three times, in case one is lost)
static bool autoOnWaiting = false;  // "start self-driving": once, and only while fresh
static uint32_t autoOnAt = 0;
// LINE-FOLLOW: the same two for "follow line" (L|0 three times, L|1 once and only while fresh)
static uint8_t lineOffLeft = 0;
static bool lineOnWaiting = false;
static uint32_t lineOnAt = 0;
enum { SLOT_AVOID, SLOT_LIGHT, SLOT_GRIP, SLOT_TRIM, SLOT_USB, SLOTS };  // settings: the latest value of each wins
static char slotCmd[SLOTS][CMD_MAX + 1];
static bool slotWaiting[SLOTS];
static uint32_t slotAt[SLOTS];
static volatile uint32_t carAsked = 0, carAskedMs = 0, cmdsSent = 0;
static volatile bool inLinkCallback = false;
static volatile uint32_t linkCallbackMs = 0;
static bool linkOk = false;
static volatile uint32_t phoneSeenMs = 0;  // when a phone last asked for anything (the page asks twice a second)
static volatile bool phoneEver = false;

static void setMotion(const char *cmd, bool isStop, uint8_t repeats = 0) {
  portENTER_CRITICAL(&linkMux);
  strcpy(driveCmd, cmd);
  driveAt = millis();
  driveWaiting = true;
  driveIsStop = isStop;
  stopRepeats = isStop ? repeats : 0;
  portEXIT_CRITICAL(&linkMux);
}

static void setDrive(int angle, int speed, int turn) {
  char c[CMD_MAX + 1];
  snprintf(c, sizeof(c), "M|%d|%d|%d", angle, speed, turn);
  setMotion(c, speed == 0 && turn == 0);
}

static void setWheel(int motor, int speed) {  // wheel test: one motor alone
  char c[CMD_MAX + 1];
  snprintf(c, sizeof(c), "W|%d|%d", motor, speed);
  setMotion(c, speed == 0);
}

static void autoOff() {  // stop self-driving; also cancels a start that has not been handed over yet
  portENTER_CRITICAL(&linkMux);
  autoOffLeft = 3;
  autoOnWaiting = false;
  lineOnWaiting = false;  // LINE-FOLLOW review fix B1: any stop cancels a waiting start of either mode
  portEXIT_CRITICAL(&linkMux);
}

static void autoOn() {
  portENTER_CRITICAL(&linkMux);
  autoOnWaiting = true;
  autoOnAt = millis();
  lineOnWaiting = false;  // LINE-FOLLOW: only one kind of start can be waiting
  portEXIT_CRITICAL(&linkMux);
}

// ---- LINE-FOLLOW: begin ----
static void lineOff() {  // stop follow line; also cancels a start that has not been handed over yet
  portENTER_CRITICAL(&linkMux);
  lineOffLeft = 3;
  lineOnWaiting = false;
  autoOnWaiting = false;  // review fix B1: any stop cancels a waiting start of either mode
  portEXIT_CRITICAL(&linkMux);
}

static void lineOn() {
  portENTER_CRITICAL(&linkMux);
  lineOnWaiting = true;
  lineOnAt = millis();
  autoOnWaiting = false;  // only one kind of start can be waiting
  portEXIT_CRITICAL(&linkMux);
}
// ---- LINE-FOLLOW: end ----

static void setSlot(uint8_t slot, const char *cmd) {
  portENTER_CRITICAL(&linkMux);
  strcpy(slotCmd[slot], cmd);
  slotAt[slot] = millis();
  slotWaiting[slot] = true;
  portEXIT_CRITICAL(&linkMux);
}

// The car asks for a command (I2C read). Answer with one waiting command or with nothing.
// Order: a wheel stop, "stop self-driving", "stop follow line", a fresh "go", a fresh "start self-driving",
// a fresh "start follow line", a fresh setting. (LINE-FOLLOW review fix B12: L|0 and L|1 added to this list.)
// The answer is always LINK_LEN bytes and starts with 0xFF (all ones), so the data wire is
// left free if the car gives up before the first byte. The car skips every byte above 0x7F.
static void onCarAsks() {
  linkCallbackMs = millis();
  inLinkCallback = true;
  uint8_t out[LINK_LEN];
  char cmd[CMD_MAX + 1] = "";
  memset(out, 0xFF, sizeof(out));
  portENTER_CRITICAL(&linkMux);
  uint32_t now = millis();  // taken inside the lock: every stamp compared below is older than this
  if (driveWaiting && driveIsStop) {
    strcpy(cmd, driveCmd);
    if (stopRepeats) stopRepeats--;
    else driveWaiting = false;
  } else if (autoOffLeft) {
    strcpy(cmd, "X|0");
    autoOffLeft--;
  } else if (lineOffLeft) {  // LINE-FOLLOW: "stop follow line", ahead of any "go"
    strcpy(cmd, "L|0");
    lineOffLeft--;
  } else if (driveWaiting) {
    if (now - driveAt <= DRIVE_FRESH_MS) strcpy(cmd, driveCmd);
    driveWaiting = false;
  }
  if (!cmd[0] && autoOnWaiting) {
    if (now - autoOnAt <= START_FRESH_MS) strcpy(cmd, "X|1");
    autoOnWaiting = false;
  }
  if (!cmd[0] && lineOnWaiting) {  // LINE-FOLLOW: a fresh "start follow line"
    if (now - lineOnAt <= START_FRESH_MS) strcpy(cmd, "L|1");
    lineOnWaiting = false;
  }
  for (uint8_t i = 0; i < SLOTS && !cmd[0]; i++) {
    if (slotWaiting[i]) {
      if (now - slotAt[i] <= SETTING_FRESH_MS) strcpy(cmd, slotCmd[i]);
      slotWaiting[i] = false;
    }
  }
  portEXIT_CRITICAL(&linkMux);
  size_t n = strlen(cmd);
  if (n) {
    out[1] = '$';
    memcpy(out + 2, cmd, n);
    out[2 + n] = '$';
    cmdsSent = cmdsSent + 1;
  }
  // If the car gave up on the last read, that answer is still sitting in the send buffer
  // (on this chip it is only emptied when a transfer ends properly). Empty it first, so
  // the car can never be handed an old answer.
  i2c_ll_txfifo_rst(I2C_LL_GET_HW(1));
  Wire1.write(out, sizeof(out));
  carAskedMs = now;
  carAsked = carAsked + 1;
  inLinkCallback = false;
}

// What the car last reported. The car writes 7 bytes to us (I2C write):
// 'T', distance mm (low, high), battery mV (low, high), flags (bit 0 = braking,
// bits 1-3 = self-driving state 0..5, bit 4 = avoid brake on, bit 5 = self-driving
// was started from the phone, bits 6-7 = follow line: 0 off, 1 following, 2 stopped: sensor not found,
// 3 stopped: line lost), straight-line trim. (LINE-FOLLOW review fix B13: bits 6-7 added here.)
// (An older car program sends 6 bytes, without the trim: still accepted.)
// LINE-FOLLOW review fix: a newer car program also writes 3 bytes 'Y', why follow line stopped (0-8),
// 1 = the run was started over the link. An older module program ignores it (not 6 or 7 bytes).
static int carMm = -1, carMv = -1, carBrake = 0, carAuto = -1, carAvoid = -1, carTrim = 99;  // 99 = not known
static int carLine = 0;  // LINE-FOLLOW: flag bits 6-7: 0 off, 1 following, 2 stopped: sensor not found, 3 stopped: line lost
static int carWhy = 0;   // LINE-FOLLOW review fix: from the 'Y' write: why follow line last stopped (the car keeps it 5 s)
static bool carLineByLink = false, carYSeen = false;  // review fix B2: the run was started over the link; a 'Y' write has arrived
static volatile uint32_t carYMs = 0;
static volatile uint32_t lineRuns = 0;  // review fix C10: follow-line runs seen (each change of the code to 1)

// Is a phone watching? Self-driving that was started from a phone must not run on with no
// phone able to stop it (page closed, phone out of range or locked, or this module has
// restarted). Self-driving started by hand on the car is not affected.
static bool phonePresent() {
  uint32_t seen = phoneSeenMs;  // read before millis(), see linkAlive()
  return phoneEver && millis() - seen < PHONE_GONE_MS;
}
static volatile uint32_t carSeenMs = 0, carReports = 0;
static bool carSeen = false, monitorCar = false;

static void onCarTells(int) {
  linkCallbackMs = millis();
  inLinkCallback = true;
  uint8_t b[8];
  int n = 0;
  while (Wire1.available()) {
    uint8_t c = Wire1.read();
    if (n < 8) b[n++] = c;
  }
  if ((n == 6 || n == 7) && b[0] == 'T') {
    carMm = b[1] | (b[2] << 8);
    carMv = b[3] | (b[4] << 8);
    carBrake = b[5] & 1;
    carAuto = (b[5] >> 1) & 7;
    if (n == 7) {
      carAvoid = (b[5] >> 4) & 1;
      carTrim = (int8_t)b[6];
    }
    carSeenMs = millis();
    carSeen = true;
    carReports = carReports + 1;
    if (((b[5] >> 5) & 1) && !phonePresent()) autoOff();  // started from a phone and no phone is watching: stop
    int lineWas = carLine;
    carLine = (b[5] >> 6) & 3;                       // LINE-FOLLOW (an older car program leaves these bits 0)
    if (carLine == 1 && lineWas != 1) lineRuns = lineRuns + 1;  // review fix C10
    // review fix B2: only a run started over the link needs a phone; without a recent 'Y' write it is not known, so every run does (as before)
    bool yFresh = carYSeen && millis() - carYMs < 1000;
    if (carLine == 1 && (!yFresh || carLineByLink) && !phonePresent()) lineOff();  // LINE-FOLLOW: following and no phone is watching: stop
  } else if (n == 3 && b[0] == 'Y') {  // LINE-FOLLOW review fix: why it stopped, and "started over the link"
    carWhy = b[1];
    carLineByLink = b[2] & 1;
    carYMs = millis();
    carYSeen = true;
  }
  inLinkCallback = false;
}

// In these two the stored time is read BEFORE millis(): the link task can store a newer
// time at any moment, and "now - newer" would wrap round to a huge number.
static bool linkAlive() {
  uint32_t asked = carAskedMs;
  return carAsked && millis() - asked < 700;
}
static bool carJustAsked() {  // stricter: the car polled within the last quarter second (it polls every 50 ms)
  uint32_t asked = carAskedMs;
  return carAsked && millis() - asked < 250;
}
static long readingAge() {
  uint32_t seen = carSeenMs;
  return carSeen ? (long)(millis() - seen) : -1L;
}

// If the car was asking and then goes quiet (switched off, restarting, or a transfer got
// stuck), restart our side of the I2C wires so we can never keep holding the sensor bus:
// first after 0.3 s, then every 0.5 s, three tries. Harmless when the car is simply off.
// Runs in its own small task, so a photo or a beep in loop() cannot hold it up.
static uint32_t slaveRestartMs = 0;
static uint8_t slaveRestarts = 0;
static void linkWatch() {
  if (!carAsked) return;
  uint32_t asked = carAskedMs;
  uint32_t callbackAt = linkCallbackMs;  // both read before millis(): "now - newer" would wrap
  uint32_t now = millis();
  if (now - asked < 300) { slaveRestarts = 0; return; }
  if (slaveRestarts >= 3) return;
  if (inLinkCallback && now - callbackAt < 100) return;  // a callback is running (a flag older than 0.1 s is stale)
  if (slaveRestarts && now - slaveRestartMs < 500) return;
  slaveRestartMs = now;
  slaveRestarts++;
  Wire1.end();
  linkOk = Wire1.begin((uint8_t)LINK_ADDR, LINK_SDA, LINK_SCL, 100000);
}

static void linkTask(void *) {
  for (;;) {
    linkWatch();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

static void linkInit() {
  Wire1.onRequest(onCarAsks);
  Wire1.onReceive(onCarTells);
  linkOk = Wire1.begin((uint8_t)LINK_ADDR, LINK_SDA, LINK_SCL, 100000);
  xTaskCreatePinnedToCore(linkTask, "link", 3072, nullptr, 2, nullptr, 1);
}

// ---------- Wi-Fi and the drive page (added 5 Dec 2026) ----------
// Two small web servers, each with its own task:
//   port 80 hands out the page and the photo (big answers, which a phone on weak Wi-Fi can drag out);
//   port 81 takes every command and status request (tiny answers).
// So a slow page or photo download on one phone can never hold up another phone's STOP.
#define CONTROL_PORT 81
static httpd_handle_t web = nullptr, control = nullptr;
static bool wifiOn = false;
static char pageOrigin[40] = "http://192.168.4.1";  // the only web page allowed to read the control answers

static void phoneHere() {  // a phone has just asked for something: one is watching
  phoneSeenMs = millis();
  phoneEver = true;
}

// One number from the request's query string. False if it is missing or not a short number.
static bool qInt(httpd_req_t *r, const char *key, int *out) {
  char q[128], v[12];
  if (httpd_req_get_url_query_str(r, q, sizeof(q)) != ESP_OK) return false;
  if (httpd_query_key_value(q, key, v, sizeof(v)) != ESP_OK) return false;
  char *end = nullptr;
  long n = strtol(v, &end, 10);
  if (end == v || *end) return false;
  *out = (int)constrain(n, -100000L, 100000L);
  return true;
}

// ---- who may make the car move (several phones can be on the Wi-Fi) ----
// 1. Each phone numbers its commands (n, rising). A command that arrives after a newer one
//    from the same phone (a packet held up on the way) is dropped.
// 2. The red STOP works from any phone and LATCHES: every phone has to let go of its button
//    and press again before the car moves. (A press remembers the STOP count it started
//    under, h; a "go" with an old h is refused.)
// 3. One driver at a time: while one phone is holding a button, another phone's "go" and
//    its ordinary button-release stops are ignored. The red STOP is never ignored.
enum { GO_OK = 0, GO_OTHER_PHONE = 1, GO_STOPPED = 2, GO_NO_CAR = 3, GO_LATE = 4, GO_BAD = 5 };
struct Phone { uint32_t ip; uint64_t seq; uint32_t seqMs; };
static Phone phones[4];
static uint32_t haltGen = 1;                 // goes up with every red STOP
static uint32_t bootId = 0;                  // LINE-FOLLOW review 2 fix R11: random, new on every start: the page tells a restart by it
static uint32_t driverIp = 0, driverMs = 0;  // the phone that is driving, and when it last said "go"

static uint32_t clientIp(httpd_req_t *r) {
  struct sockaddr_in6 a;  // the web server's sockets are IPv6-style; the IPv4 address is the last word
  socklen_t len = sizeof(a);
  int fd = httpd_req_to_sockfd(r);
  if (fd < 0 || getpeername(fd, (struct sockaddr *)&a, &len) != 0) return 0;
  return a.sin6_addr.un.u32_addr[3];
}

static int phoneFor(uint32_t ip) {  // this phone's row in the table (the oldest row is reused for a new phone)
  int oldest = 0;
  for (int i = 0; i < 4; i++) {
    if (phones[i].ip == ip) return i;
    if (phones[i].seqMs < phones[oldest].seqMs) oldest = i;
  }
  phones[oldest].ip = ip;
  phones[oldest].seq = 0;
  phones[oldest].seqMs = 0;
  return oldest;
}

// Rule 1. Also called for stops, so a "go" that was sent before the stop cannot follow it.
static bool inOrder(httpd_req_t *r, uint32_t ip) {
  char q[128], v[24];
  if (httpd_req_get_url_query_str(r, q, sizeof(q)) != ESP_OK) return false;
  if (httpd_query_key_value(q, "n", v, sizeof(v)) != ESP_OK) return false;
  uint64_t n = strtoull(v, nullptr, 10);
  uint32_t now = millis();
  int i = phoneFor(ip);
  if (phones[i].seq && n <= phones[i].seq && now - phones[i].seqMs < 30000) return false;
  phones[i].seq = n;
  phones[i].seqMs = now;
  return true;
}

static bool otherPhoneDriving(uint32_t ip) {
  return driverIp && driverIp != ip && millis() - driverMs < 400;
}

// May this request make the car move? GO_OK, or the reason why not (the page shows it).
static int mayGo(httpd_req_t *r, uint32_t ip) {
  int h = 0;
  if (!ip) return GO_BAD;  // the phone's address could not be read (its connection is already gone): move nothing
  if (!inOrder(r, ip)) return GO_LATE;
  if (!qInt(r, "h", &h)) return GO_BAD;
  if ((uint32_t)h != haltGen) return GO_STOPPED;
  if (otherPhoneDriving(ip)) return GO_OTHER_PHONE;
  driverIp = ip;
  driverMs = millis();
  return GO_OK;
}

// An ordinary stop (button let go). Obeyed unless another phone is the one driving.
static bool mayStop(httpd_req_t *r, uint32_t ip) {
  if (!ip) return true;  // address unknown: a stop is safe to obey
  inOrder(r, ip);
  if (otherPhoneDriving(ip)) return false;
  if (driverIp == ip) driverIp = 0;  // hands the car over at once
  return true;
}

static esp_err_t sendStatus(httpd_req_t *r, int deny) {
  char j[352];  // LINE-FOLLOW: was 320, room for "line" (and "why", "lrun", "drv", "boot": at most 251 characters, review 2 host test)
  phoneHere();
  int n = snprintf(j, sizeof(j),
                   "{\"mm\":%d,\"mv\":%d,\"brake\":%d,\"auto\":%d,\"age\":%ld,\"link\":%d,\"max\":%d,\"maxturn\":%d,"
                   "\"avoid\":%d,\"trim\":%d,\"photo\":%lu,\"fails\":%lu,\"snap\":%d,\"halt\":%lu,\"deny\":%d,\"line\":%d,"
                   "\"why\":%d,\"lrun\":%lu,\"drv\":%d,\"boot\":%lu}",
                   carMm, carMv, carBrake, carAuto, readingAge(), linkAlive() ? 1 : 0, MAX_SPEED, MAX_TURN, carAvoid,
                   carTrim, (unsigned long)photoCount, (unsigned long)photoFails, (photoWanted || photoBusy) ? 1 : 0,
                   (unsigned long)haltGen, deny, carLine,  // LINE-FOLLOW: "line" added at the end
                   carWhy, (unsigned long)lineRuns, otherPhoneDriving(clientIp(r)) ? 1 : 0,  // review fixes: "why", "lrun", "drv" (C6) added at the end
                   (unsigned long)bootId);  // review 2 fix R11: "boot", new on every start of this module
  if (n >= (int)sizeof(j)) n = sizeof(j) - 1;
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "Access-Control-Allow-Origin", pageOrigin);  // the page comes from port 80, the controls are on port 81
  return httpd_resp_send(r, j, n);
}

static esp_err_t onStatus(httpd_req_t *r) { return sendStatus(r, GO_OK); }

static esp_err_t onPage(httpd_req_t *r) {
  phoneHere();
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, PAGE, HTTPD_RESP_USE_STRLEN);
}

// The eyes look where the car is going (the Mac panel did the same).
static void eyesFollow(int a, int s, int t) {
  char d = 'C';
  if (t > 0 || (s && a > 112 && a < 248)) d = 'L';
  else if (t < 0 || (s && (a < 68 || a > 292))) d = 'R';
  else if (s && a >= 248 && a <= 292) d = 'D';
  targetX = d == 'L' ? -1 : (d == 'R' ? 1 : 0);
  targetY = d == 'D' ? 0.8f : 0;
  lastCommand = millis();
}

static esp_err_t onDrive(httpd_req_t *r) {  // /d?a=angle&s=speed&r=turn&n=number&h=stop count
  phoneHere();
  uint32_t ip = clientIp(r);
  int a, s, t, deny = GO_OK;
  if (!qInt(r, "a", &a) || !qInt(r, "s", &s) || !qInt(r, "r", &t)) return sendStatus(r, GO_BAD);  // a broken request moves nothing
  a = ((a % 360) + 360) % 360;
  s = constrain(s, 0, MAX_SPEED);
  t = constrain(t, -MAX_TURN, MAX_TURN);
  if (s == 0 && t == 0) {
    if (mayStop(r, ip)) { setDrive(a, 0, 0); eyesFollow(a, 0, 0); }
  } else if ((deny = mayGo(r, ip)) == GO_OK) {
    setDrive(a, s, t);
    eyesFollow(a, s, t);
  }
  return sendStatus(r, deny);
}

static esp_err_t onWheel(httpd_req_t *r) {  // /w?i=motor 0..3&s=speed&n=number&h=stop count : wheel test, one motor alone
  phoneHere();
  uint32_t ip = clientIp(r);
  int i, s, deny = GO_OK;
  if (!qInt(r, "i", &i) || !qInt(r, "s", &s)) return sendStatus(r, GO_BAD);
  i = constrain(i, 0, 3);
  s = constrain(s, -MAX_SPEED, MAX_SPEED);
  if (s == 0) {
    if (mayStop(r, ip)) setWheel(i, 0);
  } else if ((deny = mayGo(r, ip)) == GO_OK) {
    setWheel(i, s);
  }
  return sendStatus(r, deny);
}

// The red STOP: from any phone, at any time. Stops the wheels, ends self-driving, and latches (rule 2).
static esp_err_t onStop(httpd_req_t *r) {
  phoneHere();
  inOrder(r, clientIp(r));
  haltGen++;  // every STOP latches, even one that arrives late: when in doubt, the car stays stopped
  driverIp = 0;
  setMotion("M|90|0|0", true, 2);  // handed to the car three times
  autoOff();
  lineOff();  // LINE-FOLLOW (the wheel stop above already ends it on the car; this cancels a waiting start too)
  eyesFollow(90, 0, 0);
  return sendStatus(r, GO_OK);
}

static esp_err_t onAuto(httpd_req_t *r) {  // /x?on=1&n=number&h=stop count starts self-driving, /x?on=0 stops it
  phoneHere();
  int on = 0, h = 0, deny = GO_OK;
  uint32_t ip = clientIp(r);
  bool ordered = inOrder(r, ip);
  if (!qInt(r, "on", &on) || !on) {
    autoOff();  // a stop needs no permission
  } else if (!ordered) {
    deny = GO_LATE;
  } else if (!qInt(r, "h", &h)) {
    deny = GO_BAD;
  } else if ((uint32_t)h != haltGen) {
    deny = GO_STOPPED;
  } else if (!ip) {
    deny = GO_BAD;
  } else if (otherPhoneDriving(ip)) {
    deny = GO_OTHER_PHONE;
  } else if (!carJustAsked()) {
    deny = GO_NO_CAR;  // never keep a "start" for a car that is not there
  } else {
    autoOn();
  }
  return sendStatus(r, deny);
}

// LINE-FOLLOW: /l?on=1&n=number&h=stop count starts follow line, /l?on=0 stops it. Same rules as onAuto().
static esp_err_t onLine(httpd_req_t *r) {
  phoneHere();
  int on = 0, h = 0, deny = GO_OK;
  uint32_t ip = clientIp(r);
  bool ordered = inOrder(r, ip);
  if (!qInt(r, "on", &on) || !on) {
    lineOff();  // a stop needs no permission
  } else if (!ordered) {
    deny = GO_LATE;
  } else if (!qInt(r, "h", &h)) {
    deny = GO_BAD;
  } else if ((uint32_t)h != haltGen) {
    deny = GO_STOPPED;
  } else if (!ip) {
    deny = GO_BAD;
  } else if (otherPhoneDriving(ip)) {
    deny = GO_OTHER_PHONE;
  } else if (!carJustAsked()) {
    deny = GO_NO_CAR;  // never keep a "start" for a car that is not there
  } else {
    lineOn();
  }
  return sendStatus(r, deny);
}

static esp_err_t onAvoid(httpd_req_t *r) {  // /a?on=1 or 0 : brake when something is closer than 20 cm
  int on = 0;
  if (!linkAlive()) return sendStatus(r, GO_NO_CAR);  // a setting is never kept for a car that is not answering
  if (qInt(r, "on", &on)) setSlot(SLOT_AVOID, on ? "A|1" : "A|0");
  return sendStatus(r, GO_OK);
}

static esp_err_t onLight(httpd_req_t *r) {  // /c?on=1&r=&g=&b= : the sensor's light
  char c[CMD_MAX + 1];
  int on = 0, red = 0, green = 0, blue = 0;
  if (!linkAlive()) return sendStatus(r, GO_NO_CAR);
  if (qInt(r, "on", &on) && qInt(r, "r", &red) && qInt(r, "g", &green) && qInt(r, "b", &blue)) {
    snprintf(c, sizeof(c), "C|%d|%d|%d", on ? constrain(red, 0, 255) : 0, on ? constrain(green, 0, 255) : 0,
             on ? constrain(blue, 0, 255) : 0);
    setSlot(SLOT_LIGHT, c);
  }
  return sendStatus(r, GO_OK);
}

static esp_err_t onGrip(httpd_req_t *r) {  // /g?o=angle offset -90..90
  char c[CMD_MAX + 1];
  int o = 0;
  if (!linkAlive()) return sendStatus(r, GO_NO_CAR);
  if (qInt(r, "o", &o)) {
    snprintf(c, sizeof(c), "G|%d", constrain(o, -90, 90));
    setSlot(SLOT_GRIP, c);
  }
  return sendStatus(r, GO_OK);
}

static esp_err_t onTrim(httpd_req_t *r) {  // /b?b=-30..30 : straight-line trim, the car remembers it
  char c[CMD_MAX + 1];
  int b = 0;
  if (!linkAlive()) return sendStatus(r, GO_NO_CAR);
  if (qInt(r, "b", &b)) {
    snprintf(c, sizeof(c), "B|%d", constrain(b, -30, 30));
    setSlot(SLOT_TRIM, c);
  }
  return sendStatus(r, GO_OK);
}

static uint32_t photoIp = 0;  // the phone that asked for the photo: only that phone is given it
static esp_err_t onSnap(httpd_req_t *r) {  // /snap : loop() takes the photo; the page then fetches /photo.jpg
  photoIp = clientIp(r);
  photoWanted = true;
  return sendStatus(r, GO_OK);
}

// /photo.jpg : the photo just taken for the page. It is handed out once and then forgotten.
static esp_err_t onPhoto(httpd_req_t *r) {
  esp_err_t e;
  uint32_t ip = clientIp(r);
  phoneHere();
  if (!ip || ip != photoIp) return httpd_resp_send_404(r);
  if (xSemaphoreTake(jpgLock, pdMS_TO_TICKS(500)) != pdTRUE) return httpd_resp_send_404(r);
  if (webJpg) {
    httpd_resp_set_type(r, "image/jpeg");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    e = httpd_resp_send(r, (const char *)webJpg, webJpgLen);
    if (e == ESP_OK) {
      free(webJpg);
      webJpg = nullptr;
      webJpgLen = 0;
    }
  } else {
    e = httpd_resp_send_404(r);
  }
  xSemaphoreGive(jpgLock);
  return e;
}

static void addPage(httpd_handle_t server, const char *path, esp_err_t (*fn)(httpd_req_t *)) {
  httpd_uri_t u = {};
  u.uri = path;
  u.method = HTTP_GET;
  u.handler = fn;
  if (httpd_register_uri_handler(server, &u) != ESP_OK) Serial.printf("WEB could not add %s\n", path);
}

static void wifiInit() {
  if (strlen(WIFI_PASSWORD) < 8 || !strcmp(WIFI_PASSWORD, "CHANGE-ME")) {
    Serial.println("WIFI OFF: set WIFI_PASSWORD in wifi_settings.h (8 or more characters)");
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_SSID, WIFI_PASSWORD, WIFI_CHANNEL, 0, MAX_PHONES)) {  // WPA2
    Serial.println("WIFI FAILED");
    return;
  }
  snprintf(pageOrigin, sizeof(pageOrigin), "http://%s", WiFi.softAPIP().toString().c_str());

  // Port 80: the page and the photo.
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.lru_purge_enable = true;  // an idle phone connection never blocks a new one
  cfg.core_id = 0;
  cfg.max_uri_handlers = 4;
  cfg.max_open_sockets = 3;
  cfg.send_wait_timeout = 2;    // a phone that has walked away cannot hold this server for long
  cfg.recv_wait_timeout = 2;
  if (httpd_start(&web, &cfg) != ESP_OK) {
    Serial.println("WEB FAILED");
    return;
  }
  addPage(web, "/", onPage);
  addPage(web, "/photo.jpg", onPhoto);

  // Port 81: commands and status, on a task of their own, a little more urgent than the page.
  httpd_config_t cc = HTTPD_DEFAULT_CONFIG();
  cc.server_port = CONTROL_PORT;
  cc.ctrl_port = cfg.ctrl_port + 1;  // each server needs its own internal port
  cc.task_priority = cfg.task_priority + 1;
  cc.lru_purge_enable = true;
  cc.core_id = 0;
  cc.max_uri_handlers = 12;
  cc.max_open_sockets = 7;      // 3 + 7 open connections, plus 3 internal ones each, is within the system's 16
  cc.send_wait_timeout = 1;     // answers here are a few hundred bytes
  cc.recv_wait_timeout = 2;
  if (httpd_start(&control, &cc) != ESP_OK) {
    Serial.println("WEB (control) FAILED");
    return;
  }
  addPage(control, "/s", onStatus);
  addPage(control, "/d", onDrive);
  addPage(control, "/w", onWheel);
  addPage(control, "/stop", onStop);
  addPage(control, "/x", onAuto);
  addPage(control, "/l", onLine);  // LINE-FOLLOW (11 of the 12 handler places are now used)
  addPage(control, "/a", onAvoid);
  addPage(control, "/c", onLight);
  addPage(control, "/g", onGrip);
  addPage(control, "/b", onTrim);
  addPage(control, "/snap", onSnap);
  wifiOn = true;
  Serial.printf("WIFI ON %s http://%s\n", WIFI_SSID, WiFi.softAPIP().toString().c_str());
}

// ---------- Wi-Fi details card: shown for 10 s when the screen is tapped ----------
static uint32_t infoUntil = 0;
static void drawWifiCard() {
  uint16_t ink = rgb(255, 255, 255), dim = rgb(150, 170, 220);
  fillRect(0, 0, W, H, rgb(12, 18, 40));
  if (!wifiOn) {
    drawCentered(105, "Wi-Fi is off", 3, ink);
  } else {
    size_t n = strlen(WIFI_PASSWORD);
    char line[28];
    snprintf(line, sizeof(line), "Phones connected: %d", (int)WiFi.softAPgetStationNum());
    drawCentered(12, "Wi-Fi name", 2, dim);
    drawCentered(34, WIFI_SSID, 3, ink);
    drawCentered(74, "Password", 2, dim);
    drawCentered(96, WIFI_PASSWORD, n <= 17 ? 3 : (n <= 26 ? 2 : 1), ink);
    drawCentered(136, "Then open in the browser", 2, dim);
    drawCentered(158, WiFi.softAPIP().toString().c_str(), 3, ink);
    drawCentered(208, line, 2, dim);
  }
  pushFrame();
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
  } else if (cmd == "STATUS") {
    uint32_t asked = carAskedMs;
    Serial.printf("STATUS wifi=%d phones=%d i2c=%d car_asked=%lu last_ask_ms=%ld sent=%lu reports=%lu mm=%d mv=%d brake=%d auto=%d avoid=%d trim=%d photos=%lu stop_count=%lu phone_watching=%d report_age_ms=%ld line=%d why=%d\n",
                  wifiOn ? 1 : 0, wifiOn ? WiFi.softAPgetStationNum() : 0, linkOk ? 1 : 0, (unsigned long)carAsked,
                  carAsked ? (long)(millis() - asked) : -1L, (unsigned long)cmdsSent, (unsigned long)carReports, carMm, carMv,
                  carBrake, carAuto, carAvoid, carTrim, (unsigned long)photoCount, (unsigned long)haltGen, phonePresent() ? 1 : 0, readingAge(),
                  carLine, carWhy);  // LINE-FOLLOW: line= added at the end (review fix: why= too)
  } else if (cmd.startsWith("MON ")) {
    monitorCar = cmd.charAt(4) == '1';
    Serial.println(monitorCar ? "OK MON on" : "OK MON off");
  } else if (cmd.startsWith("CAR ")) {  // one command to the car; driving goes through DRIVE so the limits apply
    String c = cmd.substring(4);
    bool ok = c.length() && c.length() <= CMD_MAX && strchr("CGABXL", c.charAt(0));  // LINE-FOLLOW: L added
    for (size_t i = 0; ok && i < c.length(); i++) {
      char ch = c.charAt(i);
      if (ch < 32 || ch > 126 || ch == '$') ok = false;  // one command only: no second command hidden behind a '$'
    }
    if (!ok) Serial.println("ERROR CAR");
    else {
      if (c == "X|0") { autoOff(); Serial.println("OK CAR"); }
      else if (c == "X|1") { phoneHere(); autoOn(); Serial.println("OK CAR (stops after 5 s unless a phone has the page open)"); }
      else if (c.charAt(0) == 'X') Serial.println("ERROR CAR");  // only X|1 and X|0 exist
      else if (c == "L|0") { lineOff(); Serial.println("OK CAR"); }  // LINE-FOLLOW
      else if (c == "L|1") { phoneHere(); lineOn(); Serial.println("OK CAR (stops after 5 s unless a phone has the page open)"); }
      else if (c.charAt(0) == 'L') Serial.println("ERROR CAR");  // only L|1 and L|0 go through here
      else { setSlot(SLOT_USB, c.c_str()); Serial.println("OK CAR"); }
    }
  } else if (cmd.startsWith("DRIVE ")) {
    int a, s, t;
    if (sscanf(cmd.c_str() + 6, "%d %d %d", &a, &s, &t) == 3) {
      setDrive(((a % 360) + 360) % 360, constrain(s, 0, MAX_SPEED), constrain(t, -MAX_TURN, MAX_TURN));
      Serial.println("OK DRIVE");
    } else {
      Serial.println("ERROR DRIVE");
    }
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
  jpgLock = xSemaphoreCreateMutex();
  haltGen = (esp_random() % 30000) + 1;
  bootId = esp_random() % 1000000000UL;  // LINE-FOLLOW review 2 fix R11: a new number on every start (JSON "boot")
  linkInit();
  wifiInit();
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
  static uint32_t shownReports = 0;
  if (monitorCar && carReports != shownReports) {  // MON 1: show each new reading from the car
    shownReports = carReports;
    Serial.printf("CAR> T %d %d %d auto=%d line=%d why=%d\n", carMm, carMv, carBrake, carAuto, carLine, carWhy);  // review fix B15: line= why= added
  }
  bool btn = digitalRead(BTN_A) == LOW || digitalRead(BTN_B) == LOW;
  if (photoWanted) {  // asked for from the phone page
    photoWanted = false;
    photoBusy = true;
    takePhoto(false, true);
    photoBusy = false;
  }
  if (btn && !lastBtn) takePhoto(false);
  lastBtn = btn;

  bool t = touched();
  if (t && !wasTouching) {  // tap the screen: blink and giggle, and show (or hide) the Wi-Fi details
    blinkDir = -1;
    beep(1200, 40);
    beep(1500, 40);
    infoUntil = (infoUntil && millis() < infoUntil) ? 0 : millis() + 10000;
  }
  wasTouching = t;

  if (infoUntil && millis() < infoUntil) {
    drawWifiCard();
  } else {
    infoUntil = 0;
    updateEyes();
  }
  delay(15);
}
