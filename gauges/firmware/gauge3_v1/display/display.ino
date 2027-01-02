// =============================================================================
// gauge3_v1 / display.ino  -  ONE sketch for all 3 gauge displays
// Board : Waveshare ESP32-S3-Touch-LCD-2.1 (ESP32-S3R8, 16 MB flash, 8 MB OPI PSRAM)
// Panel : 2.1in 480x480 round RGB IPS, ST7701 (3-wire SPI init via TCA9554 IO expander)
// FQBN  : esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=custom,CDCOnBoot=cdc,USBMode=hwcdc
//
// Pins, ST7701 init sequence, TCA9554 and QMI8658 drivers are the OFFICIAL Waveshare
// demo files (see Display_ST7701.*, TCA9554PWR.*, I2C_Driver.*, Gyro_QMI8658.* headers).
// Touch (CST820) is NOT initialised.  Buzzer = TCA9554 EXIO8 (high = on, per Waveshare
// ESP-IDF demo main/Buzzer/Buzzer.c).
//
// Gauge role: 1 = EGT, 2 = BOOST/EBP, 3 = UTILITY.
//   * compile-time default: -DGAUGE_ROLE_DEFAULT=n  (or edit below)
//   * runtime: type "role 2" on USB serial (115200). Saved in NVS, survives reflash.
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include "esp_lcd_panel_rgb.h"
#include "freertos/semphr.h"

#include "I2C_Driver.h"
#include "TCA9554PWR.h"
#include "Display_ST7701.h"
#include "Gyro_QMI8658.h"
#include "g3_packet.h"
#include "looks.h"
#include "esp_heap_caps.h"
#include "esp32s3/rom/cache.h"

#ifndef GAUGE_ROLE_DEFAULT
#define GAUGE_ROLE_DEFAULT 1
#endif
#define FW_VERSION "gauge3_v1 display 1.7"   // 1.3: picture swap waits for the right event; bench commands freeze, pclk; signal strength in info
                                             // 1.4: all three gauges beep together; bench command shot
                                             // 1.5: the sketch feeds the panel itself (no more stale dashes at the left of every 10th row)
                                             // 1.6: tilt read from the right sensor axes (checked by hand on a board)
                                             // 1.7: picture clocking: command clock turns a screen's picture upright (costs drawing speed, see below)

// IMU axes of this board, checked by hand on Jan 1 2027 (a screen held upright, facing the viewer, picture the right way up):
//   +x = up in the picture, +y = right in the picture, +z = into the screen (away from the viewer). An axis reads +1 g when it points up.
// The signs are for a gauge that faces the driver. NOT checked in the truck yet. Use the "imu" command to see raw values.
#define IMU_PITCH_SIGN  1.0f
#define IMU_ROLL_SIGN   1.0f
#define BUZZ_ON_MS      200
#define BUZZ_OFF_MS     200
#define FRAME_MIN_MS    33         // cap at ~30 fps

// Console on BOTH ports: the native USB port and UART0 (the USB-UART chip, if this board's USB-C socket goes there).
class DualPrint : public Print {
 public:
  size_t write(uint8_t c) override { Serial.write(c); Serial0.write(c); return 1; }
  size_t write(const uint8_t* b, size_t n) override { Serial.write(b, n); Serial0.write(b, n); return n; }
} Con;
static Preferences prefs;
static UiLocal L;
static G3Packet pkt;                       // latest accepted packet (copy)
static portMUX_TYPE rx_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool rx_new = false;
static G3Packet rx_buf;
static volatile uint32_t rx_ms = 0, rx_count = 0, rx_bad = 0;
static uint32_t last_seq = 0, lost = 0, got = 0;
static bool have_pkt = false;

static uint16_t* fbs[2] = {nullptr, nullptr};          // the two pictures, in PSRAM. This sketch owns them (no_fb)
static int back = 1;                                   // the one being drawn
static uint16_t* volatile fb_front = nullptr;          // the one the panel is fed from
static uint16_t* volatile fb_next = nullptr;           // the one it switches to when its next picture starts
#define BB_PX ESP_PANEL_LCD_RGB_BOUNCE_BUF_SIZE        // pixels in one block the driver sends (10 rows)
static uint8_t* bb_addr[2] = {nullptr, nullptr};       // the driver's two blocks, learned when it starts
static volatile uint32_t bb_fix = 0;                   // blocks where the driver named the wrong one, since the last "info"
static SemaphoreHandle_t swap_sem;                    // given when the panel has started reading the swapped-in buffer
static volatile uint32_t vsync_n = 0;                 // pictures sent to the panel since the last "info"
static uint32_t swap_late = 0;                        // swaps that were not confirmed in time since the last "info"
static bool frozen = false;                           // bench: "freeze" stops drawing
static volatile int32_t rs_n = 0, rs_sum = 0, rs_min = 0, rs_max = -128;   // hub signal strength (dBm) since the last "info"
static uint32_t rx_buf_ms = 0;                        // this board's clock when rx_buf arrived
static uint32_t hub_dt = 0;                           // hub clock minus this board's clock, from the latest packet
static bool buzz_want = false;                        // an alarm with a buzzer is on and not muted

static bool demo_mode = false;
static int demo_idx = 0;
static uint32_t demo_next = 0;

static float pitch_f = 0, roll_f = 0, pitch0 = 0, roll0 = 0;
// ---- picture clocking ----
// Each screen can turn its own picture so that it stands upright, however the round screen sits in the pod.
// The angle is measured ONCE, when the owner asks ("clock" on the screen's USB port), and saved. It is NOT followed
// while driving: corners, braking and hills push on the sensor too, and the picture would swing.
// COST, measured Jan 1 2027 (FACTORY look, no data): straight 50 ms a picture, turned 87 ms (16 -> 10 pictures a second).
// Every turned picture is copied once more through the slow outside memory. Until drawing is changed to redo only
// what changed, SET LEVEL on the knob does NOT clock the screens (CLOCK_ON_SET_LEVEL 0): nobody gets slow by accident.
#define CLOCK_ON_SET_LEVEL 0
#define CLOCK_MIN_DEG 1.5f                               // less than this counts as straight: no turning, no cost
#define CLOCK_MIN_G   0.5f                               // the screen must stand at least this upright to tell which way is up
static float clock_deg = 0, clock_c = 1, clock_s = 0;    // degrees clockwise, as the viewer sees it. 0 = the picture as built
static uint16_t* rot_src = nullptr;                      // when clock_deg is not 0, the upright picture is drawn here first
static uint8_t rot_clear = 0;                            // pictures left in which the corners are cleared
static float g_slow[3] = {0, 0, 0};                      // slow average of the sensor (about 1.5 s), for measuring
static bool g_slow_ok = false;
static uint8_t last_reset[3], last_zero, last_bright_cnt;
static bool counters_init = false;
static int cur_bright = -1;
static bool buzz_state = false;
static uint32_t hist_next = 0;
static int last_util_page = -1;
static uint32_t fr_n = 0, fr_us = 0, fr_max = 0, fr_t0 = 0;   // drawing speed since the last "info"
static uint8_t my_look = LOOK_DEFAULT, saved_look = LOOK_DEFAULT; static uint32_t look_t = 0;   // kept, so NO SIGNAL and the start-up screen match

// ---------------------------------------------------------------- ESP-NOW
static void on_recv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (!g3_check(data, len)) { rx_bad = rx_bad + 1; return; }
  int r = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  portENTER_CRITICAL(&rx_mux);
  memcpy(&rx_buf, data, sizeof rx_buf);
  rx_new = true; rx_buf_ms = millis();
  rs_n = rs_n + 1; rs_sum = rs_sum + r; if (r < rs_min) rs_min = r; if (r > rs_max) rs_max = r;
  portEXIT_CRITICAL(&rx_mux);
  rx_ms = millis(); rx_count = rx_count + 1;
}

static IRAM_ATTR bool on_vsync(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  vsync_n = vsync_n + 1;       // only counted, for "info"
  return false;
}
// ---- feeding the panel ----
// The driver sends the picture in blocks of 10 rows from two small buffers in fast memory, in turn: block 0 from
// buffer 0, block 1 from buffer 1, block 2 from buffer 0 ... It restarts at buffer 0 at every vsync. When a buffer
// has gone out, the driver asks here for the block that goes out after the one now being sent.
// The driver names the buffer to fill from a running count of those requests. In this build that count is never
// set right again, so once it is out of step (seen on some starts, and once right after a new setting was saved to
// flash; what sets it off is NOT proven) it names the wrong buffer for good: the one that is going out at that moment.
// Seen on the bench (Jan 1 2027) as short stale dashes at the left of every 10th row, on two of three screens, until a restart.
// So this does not use the buffer the driver names. The block's position says which buffer it goes out from.
static IRAM_ATTR bool on_bounce_empty(esp_lcd_panel_handle_t, void* buf, int pos_px, int len_bytes, void*) {
  int blk = pos_px / BB_PX;
  if (blk < 2 && !bb_addr[blk]) bb_addr[blk] = (uint8_t*)buf;   // the first two requests come from the driver's start, in order
  uint8_t* dst = bb_addr[blk & 1] ? bb_addr[blk & 1] : (uint8_t*)buf;
  if (dst != (uint8_t*)buf) bb_fix = bb_fix + 1;
  const uint16_t* f = fb_front;
  if (!f) { memset(dst, 0, len_bytes); return false; }
  memcpy(dst, (const uint8_t*)f + (size_t)pos_px * 2, len_bytes);
  // fetch the next block from PSRAM into the cache now, so that the next copy is fast (the driver does the same)
  int next_px = pos_px + BB_PX;
  const uint16_t* nf = f;
  if (next_px >= 480 * 480) { next_px = 0; nf = fb_next; }
  Cache_Start_DCache_Preload((uint32_t)((const uint8_t*)nf + (size_t)next_px * 2), len_bytes, 0);
  return false;
}
// The last block of a picture has just been copied. From here on the panel is fed from fb_next, and the picture
// it was fed from is free to be drawn into. (Vsync comes about 1 ms later and is the wrong moment for this.)
static IRAM_ATTR bool on_fb_done(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  fb_front = fb_next;
  BaseType_t hp = pdFALSE;
  xSemaphoreGiveFromISR(swap_sem, &hp);
  return hp == pdTRUE;
}
// Called by LCD_Init() when the panel is made and before it starts sending.
void LCD_BeforeStart() {
  swap_sem = xSemaphoreCreateBinary();
  for (int i = 0; i < 2; i++) {
    fbs[i] = (uint16_t*)heap_caps_aligned_alloc(64, 480 * 480 * 2, MALLOC_CAP_SPIRAM);
    if (fbs[i]) memset(fbs[i], 0, 480 * 480 * 2);
  }
  if (!fbs[0] || !fbs[1]) { fbs[0] = fbs[1] = nullptr; printf("no memory for the pictures\r\n"); }
  fb_front = fbs[0]; fb_next = fbs[0];
  esp_lcd_rgb_panel_event_callbacks_t cbs = {};
  cbs.on_vsync = on_vsync;
  cbs.on_bounce_empty = on_bounce_empty;
  cbs.on_frame_buf_complete = on_fb_done;
  esp_lcd_rgb_panel_register_event_callbacks(panel_handle, &cbs, nullptr);
}

static void buzzer(bool on) {
  if (on == buzz_state) return;
  buzz_state = on;
  Set_EXIO(EXIO_PIN8, on ? High : Low);
}
// The beat runs on the HUB's clock, so the three gauges beep together. Called several times per picture, because
// drawing one picture takes longer than a tenth of a beat.
static void buzz_update() { buzzer(buzz_want && ((millis() + hub_dt) % (BUZZ_ON_MS + BUZZ_OFF_MS)) < BUZZ_ON_MS); }

// Bench: send a picture buffer to the PC as text. One line per row: "S<row> <count>*<colour> ..." in hex, RGB565.
// which 0 = the buffer the panel shows, 1 = the other one. Only on the native USB port.
static void shot(int which) {
  const uint16_t* fb = which ? fbs[back] : (const uint16_t*)fb_front;
  if (!fb) { Serial.println("SHOT: no picture memory"); return; }
  static char line[4096];
  uint32_t sum = 0;
  Serial.setTxTimeoutMs(250);
  Serial.printf("SHOT BEGIN %d 480 480\n", which);
  for (int y = 0; y < 480; y++) {
    const uint16_t* r = fb + y * 480;
    int n = sprintf(line, "S%03d", y);
    for (int x = 0; x < 480;) {
      int x0 = x; uint16_t c = r[x];
      while (x < 480 && r[x] == c) x++;
      n += sprintf(line + n, " %x*%x", x - x0, c);
      sum += (uint32_t)(x - x0) * c;
    }
    line[n++] = '\n';
    int off = 0; uint32_t t0 = millis();
    while (off < n && millis() - t0 < 3000) { off += Serial.write((const uint8_t*)line + off, n - off); if (off < n) delay(1); }
  }
  Serial.printf("SHOT END sum=%08lx\n", (unsigned long)sum);
  Serial.flush();
  Serial.setTxTimeoutMs(0);
}

static void set_toast(const char* s) { strncpy(L.toast, s, sizeof L.toast - 1); L.toast_until = millis() + 1500; }

// ---------------------------------------------------------------- picture clocking
static void clock_set(float deg, bool save) {
  while (deg > 180) deg -= 360;
  while (deg < -180) deg += 360;
  if (fabsf(deg) < CLOCK_MIN_DEG) deg = 0;
  if (deg != 0 && !rot_src) {
    rot_src = (uint16_t*)heap_caps_aligned_alloc(64, 480 * 480 * 2, MALLOC_CAP_SPIRAM);
    if (!rot_src) { Con.println(F("clock: no memory, the picture stays as built")); deg = 0; }
  }
  bool changed = deg != clock_deg;
  clock_deg = deg; clock_c = cosf(deg * 0.0174532925f); clock_s = sinf(deg * 0.0174532925f); rot_clear = 2;
  if (save && (changed || !prefs.isKey("clk"))) prefs.putFloat("clk", clock_deg);
}
// Pitch and roll in degrees from a sensor reading, in the frame of the clocked picture.
static void tilt_from(float ax, float ay, float az, float* pitch, float* roll) {
  float up = ax * clock_c + ay * clock_s, right = -ax * clock_s + ay * clock_c;   // along the picture's up and right
  // PITCH + = nose UP. The gauge faces the driver, so nose up tips the screen back, toward the roof: z goes negative.
  // ROLL  + = leaning LEFT (left side down). As the driver sees it the screen turns counter-clockwise: "right" goes positive.
  *pitch = IMU_PITCH_SIGN * atan2f(-az, sqrtf(ax * ax + ay * ay)) * 57.2958f;
  *roll  = IMU_ROLL_SIGN  * atan2f(right, sqrtf(up * up + az * az)) * 57.2958f;
}
// Measure which way is up and turn the picture to it. False = the screen lies too flat to tell, nothing changed.
static bool clock_measure() {
  if (!g_slow_ok || !L.imu_ok) return false;
  float ax = g_slow[0], ay = g_slow[1];
  if (ax * ax + ay * ay < CLOCK_MIN_G * CLOCK_MIN_G) return false;
  clock_set(atan2f(ay, ax) * 57.2958f, true);
  tilt_from(g_slow[0], g_slow[1], g_slow[2], &pitch_f, &roll_f);   // the tilt filter starts again in the new frame
  return true;
}
// Copy the upright picture src into dst, turned clockwise by the clock angle about the centre. Only the round part
// that the panel shows. Nearest pixel, 16.16 fixed point.
// It works in small square tiles, not in whole rows: the pixels a turned row needs lie on a slope through the
// upright picture, a different memory row every few pixels. Both pictures are in the slow outside memory (PSRAM)
// behind a 32 KB cache that the panel feed empties all the time. A tile keeps the reading in one small patch.
#define ROT_TILE 32                                      // measured: 32 and 64 are the same, whole rows are 5 % slower
__attribute__((optimize("O2")))
static void rotate_into(uint16_t* dst, const uint16_t* src, bool clear_corners) {
  static int16_t X0[480], X1[480]; static int32_t RX[480], RY[480]; static float have_c = 2, have_s = 2;
  const float c = clock_c, s = clock_s, M = 239.5f, R = 239.0f;   // R: half a pixel inside the edge, so no read can fall outside
  const int32_t C = (int32_t)lroundf(c * 65536.f), S = (int32_t)lroundf(s * 65536.f);
  if (have_c != c || have_s != s) {                       // per row: where the round part starts and ends, and where x = 0 comes from
    for (int y = 0; y < 480; y++) {
      float dy = y - M, h2 = R * R - dy * dy, h = h2 > 0 ? sqrtf(h2) : -1;
      X0[y] = h < 0 ? 480 : (int16_t)ceilf(M - h); X1[y] = h < 0 ? -1 : (int16_t)floorf(M + h);
      RX[y] = (int32_t)lroundf((M - M * c + dy * s) * 65536.f) + 32768;   // + half a pixel: the shift below then rounds
      RY[y] = (int32_t)lroundf((M + M * s + dy * c) * 65536.f) + 32768;
    }
    have_c = c; have_s = s;
  }
  if (clear_corners) for (int y = 0; y < 480; y++) {
    uint16_t* d = dst + y * 480; int a = X0[y] > 480 ? 480 : X0[y], b = X1[y];
    memset(d, 0, (size_t)a * 2); if (b < 479) memset(d + b + 1, 0, (size_t)(479 - b) * 2);
  }
  const int T = ROT_TILE;
  for (int ty = 0; ty < 480; ty += T) {
    int ye = ty + T > 480 ? 480 : ty + T;
    for (int tx = 0; tx < 480; tx += T) {
      for (int y = ty; y < ye; y++) {
        int x0 = tx > X0[y] ? tx : X0[y], x1 = tx + T - 1 < X1[y] ? tx + T - 1 : X1[y];
        if (x0 > x1) continue;
        int32_t sx = RX[y] + x0 * C, sy = RY[y] - x0 * S;
        uint16_t* d = dst + y * 480 + x0;
        for (int n = x1 - x0 + 1; n > 0; n--, sx += C, sy -= S) *d++ = src[(sy >> 16) * 480 + (sx >> 16)];
      }
    }
  }
}

// ---------------------------------------------------------------- serial
static void help() {
  Con.println(F("\n" FW_VERSION " commands:"));
  Con.println(F("  help          this list"));
  Con.println(F("  info          role, link quality, packet counters"));
  Con.println(F("  role <1|2|3>  set gauge role (1 EGT, 2 BOOST/EBP, 3 UTILITY), saved in NVS"));
  Con.println(F("  demo [on|off] cycle built-in preview screens without the hub"));
  Con.println(F("  buzz          sound buzzer 0.3 s"));
  Con.println(F("  imu           print raw accelerometer and pitch/roll"));
  Con.println(F("  clock [deg|off]  turn the picture. No number = measure which way is up now and turn to it. Saved."));
  Con.println(F("                A turned picture draws slower (about 10 a second, not 16 to 19)"));
  Con.println(F("  freeze [on|off]  bench: stop drawing, the last picture stays"));
  Con.println(F("  pclk <6..24>  bench: pixel clock in MHz, not saved (16 is the starting value)"));
  Con.println(F("  shot [other]  bench: send the picture in memory to the PC as text (native USB port only)"));
}
static void serial_poll(Stream& S, char* line, int& n) {
  while (S.available()) {
    char c = S.read();
    if (c == '\r') continue;
    if (c != '\n' && n < 63) { line[n++] = c; continue; }
    line[n] = 0; n = 0;
    char* cmd = strtok(line, " "); char* arg = strtok(nullptr, " ");
    if (!cmd) continue;
    if (!strcmp(cmd, "help")) help();
    else if (!strcmp(cmd, "role")) {
      int r = arg ? atoi(arg) : 0;
      if (r < 1 || r > 3) { Con.println(F("usage: role 1|2|3")); continue; }
      L.role = r; prefs.putUChar("role", r); L.hist_n = 0;
      Con.printf("role = %d (saved)\n", r);
    } else if (!strcmp(cmd, "info")) {
      uint32_t age = millis() - rx_ms;
      Con.printf("%s  role=%d  link=%s  last_rx=%lu ms ago  rx=%lu bad=%lu lost=%lu  quality=%.1f%%  bright=%d\n",
                    FW_VERSION, L.role, L.link_ok ? "OK" : "NO SIGNAL", (unsigned long)age, (unsigned long)rx_count,
                    (unsigned long)rx_bad, (unsigned long)lost, L.link_quality, cur_bright);
      Con.printf("look=%s%s\n", my_look < LOOK_COUNT ? G3_LOOKS[my_look].name : "?", ui_look_built(my_look) ? "" : " (not in this build, BLACKOUT draws)");
      Con.printf("MAC %s  ESP-NOW ch %d  net_id 0x%02X  PSRAM free %u\n", WiFi.macAddress().c_str(), G3_WIFI_CHANNEL, G3_NET_ID, (unsigned)ESP.getFreePsram());
      portENTER_CRITICAL(&rx_mux);
      int32_t sn = rs_n, ss = rs_sum, smn = rs_min, smx = rs_max; rs_n = 0; rs_sum = 0; rs_min = 0; rs_max = -128;
      portEXIT_CRITICAL(&rx_mux);
      if (sn) Con.printf("hub signal: %ld packets  avg=%.1f dBm  weakest=%ld  strongest=%ld\n", (long)sn, ss / (float)sn, (long)smn, (long)smx);
      else Con.println(F("hub signal: no packets since the last info"));
      Wire.beginTransmission(0x20); bool io = Wire.endTransmission() == 0;      // TCA9554: only on the Waveshare board
      uint32_t ms = millis() - fr_t0;
      Con.printf("board=%s  tilt=%s  clock=%.1f deg  draw avg=%.1f ms max=%.1f ms  fps=%.1f  panel=%.1f Hz  late_swaps=%lu  driver_miscount=%s (%lu blocks put right)%s\n",
                 io ? "SCREEN" : "NOT A GAUGE SCREEN", L.imu_ok ? "OK" : "none", clock_deg,
                 fr_n ? fr_us / 1000.f / fr_n : 0.f, fr_max / 1000.f, ms ? fr_n * 1000.f / ms : 0.f, ms ? vsync_n * 1000.f / ms : 0.f,
                 (unsigned long)swap_late, bb_fix ? "YES" : "no", (unsigned long)bb_fix, frozen ? "  FROZEN" : "");
      fr_n = fr_us = fr_max = 0; fr_t0 = millis(); vsync_n = 0; swap_late = 0; bb_fix = 0;
    } else if (!strcmp(cmd, "demo")) {
      demo_mode = !(arg && !strcmp(arg, "off")); demo_next = 0;
      Con.printf("demo %s\n", demo_mode ? "on" : "off");
    } else if (!strcmp(cmd, "buzz")) { buzzer(true); delay(300); buzzer(false); }
    else if (!strcmp(cmd, "shot")) shot(arg && !strcmp(arg, "other") ? 1 : 0);
    else if (!strcmp(cmd, "freeze")) {
      frozen = !(arg && !strcmp(arg, "off"));
      Con.printf("freeze %s\n", frozen ? "on (the picture stands still)" : "off");
    } else if (!strcmp(cmd, "pclk")) {
      float m = arg ? atof(arg) : 0;
      if (m < 6 || m > 24) { Con.println(F("usage: pclk <6..24>   (MHz; 16 is the starting value)")); continue; }
      esp_err_t e = esp_lcd_rgb_panel_set_pclk(panel_handle, (uint32_t)(m * 1e6f));
      Con.printf("pclk %.1f MHz = about %.1f pictures per second%s\n", m, m * 1e6f / (548.f * 499.f), e == ESP_OK ? " (not saved)" : "  REFUSED");
    }
    else if (!strcmp(cmd, "imu")) {
      Con.printf("accel g: x=%.3f y=%.3f z=%.3f  pitch=%.1f roll=%.1f (zero p=%.1f r=%.1f)  clock=%.1f\n",
                    Accel.x, Accel.y, Accel.z, L.pitch, L.roll, pitch0, roll0, clock_deg);
    } else if (!strcmp(cmd, "clock")) {
      if (!arg) {
        if (!clock_measure()) { Con.println(F("clock: the screen lies too flat to tell which way is up (or no tilt sensor). Stand it up, or type: clock <degrees>")); continue; }
      } else clock_set(!strcmp(arg, "off") ? 0 : atof(arg), true);
      Con.printf("clock = %.1f degrees (saved)%s\n", clock_deg, clock_deg ? "" : "  = the picture as built");
    } else Con.println(F("unknown command - type help"));
  }
}

// ---------------------------------------------------------------- IMU
static void imu_update() {
  static uint32_t next = 0;
  if (millis() < next) return;
  next = millis() + 50;
  getAccelerometer();
  float ax = Accel.x, ay = Accel.y, az = Accel.z;
  float mag = sqrtf(ax * ax + ay * ay + az * az);
  L.imu_ok = mag > 0.5f && mag < 1.5f;
  if (L.imu_ok) {
    const float raw[3] = {ax, ay, az};
    for (int i = 0; i < 3; i++) g_slow[i] = g_slow_ok ? g_slow[i] + 0.04f * (raw[i] - g_slow[i]) : raw[i];
    g_slow_ok = true;
  }
  float pr, rr; tilt_from(ax, ay, az, &pr, &rr);
  pitch_f += 0.15f * (pr - pitch_f); roll_f += 0.15f * (rr - roll_f);
  L.pitch = pitch_f - pitch0; L.roll = roll_f - roll0;
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);      // native USB (CDC)
  Serial0.begin(115200);     // UART0 (USB-UART chip)
  Serial.setTxTimeoutMs(0);  // never wait for a PC that is not listening
  delay(200);
  prefs.begin("g3disp", false);
  L.role = prefs.getUChar("role", GAUGE_ROLE_DEFAULT);
  if (L.role < 1 || L.role > 3) L.role = 1;
  my_look = saved_look = prefs.getUChar("look", LOOK_DEFAULT);
  for (int g = 0; g < 3; g++) pkt.look[g] = my_look;
  pitch0 = prefs.getFloat("p0", 0); roll0 = prefs.getFloat("r0", 0);
  if (prefs.isKey("clk")) clock_set(prefs.getFloat("clk", 0), false);

  // --- board bring-up, order as in the Waveshare LVGL_Arduino demo ---
  I2C_Init();
  TCA9554PWR_Init(0x00);           // all EXIO = outputs
  Set_EXIO(EXIO_PIN8, Low);        // buzzer off
  QMI8658_Init();
  LCD_Init();                      // ST7701 reset + init + RGB panel + backlight (touch skipped). Calls LCD_BeforeStart()
  ui_face_buf = (uint16_t*)heap_caps_malloc(480 * 480 * 2, MALLOC_CAP_SPIRAM);   // may be null: the looks then draw without it

  // --- ESP-NOW receiver ---
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(G3_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) Con.println(F("ESP-NOW init FAILED"));
  esp_now_register_recv_cb(on_recv);

  Set_Backlight(60);
  Con.printf("%s  role=%d  type 'help'\n", FW_VERSION, L.role);
}

static void handle_packet() {
  if (!rx_new) return;
  portENTER_CRITICAL(&rx_mux);
  memcpy(&pkt, &rx_buf, sizeof pkt); rx_new = false; hub_dt = pkt.hub_ms - rx_buf_ms;
  portEXIT_CRITICAL(&rx_mux);
  if (have_pkt) { uint32_t d = pkt.seq - last_seq; if (d > 1 && d < 1000) lost += d - 1; }
  last_seq = pkt.seq; got++; have_pkt = true;
  L.link_quality = 100.f * got / (float)(got + lost);
  if (!counters_init) {
    memcpy(last_reset, pkt.reset_count, 3); last_zero = pkt.imu_zero_count; last_bright_cnt = pkt.bright_count;
    counters_init = true;
  }
  int g = L.role - 1;
  if (pkt.reset_count[g] != last_reset[g]) { set_toast("PEAK RESET"); L.hist_n = 0; }
  memcpy(last_reset, pkt.reset_count, 3);
  if (pkt.bright_count != last_bright_cnt) { char b[24]; snprintf(b, sizeof b, "BRIGHT %u%%", pkt.brightness); set_toast(b); last_bright_cnt = pkt.bright_count; }
  if (pkt.imu_zero_count != last_zero) {
    last_zero = pkt.imu_zero_count;
    // SET LEVEL (hold on gauge 3's PITCH / ROLL page): gauge 3 zeroes its tilt.
    // With CLOCK_ON_SET_LEVEL 1 every screen also turns its own picture upright (see the cost at "picture clocking").
    bool clocked = CLOCK_ON_SET_LEVEL && clock_measure();
    if (L.role == 3) { pitch0 = pitch_f; roll0 = roll_f; prefs.putFloat("p0", pitch0); prefs.putFloat("r0", roll0); }
    if (clocked || L.role == 3) set_toast("LEVEL SET");
  }
  if (pkt.brightness != cur_bright && pkt.brightness >= 1 && pkt.brightness <= 100) { cur_bright = pkt.brightness; Set_Backlight(cur_bright); }
  if (pkt.look[g] != my_look) { my_look = pkt.look[g]; look_t = millis(); }
  if (my_look != saved_look && millis() - look_t > 10000) { saved_look = my_look; prefs.putUChar("look", my_look); }   // after 10 s, so trying looks does not wear the memory
  if (L.role == 3 && pkt.util_page != last_util_page) { last_util_page = pkt.util_page; L.hist_n = 0; }
}

static void render_frame(const G3Packet& p) {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < FRAME_MIN_MS) return;
  last = now;
  L.now_ms = now;
  if (!fbs[back]) return;
  bool turn = clock_deg != 0 && rot_src;
  Canvas cv{turn ? rot_src : fbs[back], 480, 480};
  uint32_t t = micros();
  ui_render(cv, p, L);
  if (turn) { rotate_into(fbs[back], rot_src, rot_clear > 0); if (rot_clear) rot_clear--; }
  t = micros() - t; fr_n++; fr_us += t; if (t > fr_max) fr_max = t;
  buzz_update();
  fb_next = fbs[back];                                                  // the panel switches to it when its next picture starts
  xSemaphoreTake(swap_sem, 0);                                          // forget the end of an older picture
  if (xSemaphoreTake(swap_sem, pdMS_TO_TICKS(100)) != pdTRUE) swap_late++;   // wait until the panel is fed from the new one (see on_fb_done)
  back ^= 1;
  buzz_update();
}

void loop() {
  static char b1[64], b2[64]; static int n1 = 0, n2 = 0;
  serial_poll(Serial, b1, n1); serial_poll(Serial0, b2, n2);
  imu_update();
  if (frozen) { buzz_want = false; buzzer(false); delay(5); return; }
  if (demo_mode) {
    if (millis() >= demo_next) {
      demo_next = millis() + 3000;
      int n = ui_demo_count();
      for (int k = 0; k < n; k++) { demo_idx = (demo_idx + 1) % n; if (ui_demo_role(demo_idx) == L.role || ui_demo_role(demo_idx) == 0) break; }
    }
    buzz_want = false;
    static G3Packet dp; UiLocal save = L;
    ui_demo_build(demo_idx, dp, L);
    for (int g = 0; g < 3; g++) dp.look[g] = my_look;
    L.now_ms = millis(); if (L.toast_until) L.toast_until = L.now_ms + 1000;
    if (L.role == 3 && dp.util_page == UP_TILT) { L.pitch = save.pitch; L.roll = save.roll; L.imu_ok = save.imu_ok; }
    render_frame(dp);
    UiLocal keep = L; L = save; (void)keep;
    buzz_want = false; buzzer(false);
    return;
  }
  handle_packet();
  L.link_ok = have_pkt && (millis() - rx_ms) < G3_LINK_TIMEOUT_MS;
  if (L.link_ok && millis() >= hist_next) {
    hist_next = millis() + 1000;
    bool ok; float v = ui_hist_value(L.role, pkt, &ok);
    if (ok) ui_hist_push(L, v);
  }
  // buzzer: ALL three gauges beep for every alarm that has a buzzer (the owner, Jan 1 2027). Before, only the gauge
  // that owns the alarm beeped.
  buzz_want = L.link_ok && (pkt.alarms & A_BUZZ_ALL) && !(pkt.flags & F_MUTED);
  buzz_update();
  render_frame(pkt);
}
