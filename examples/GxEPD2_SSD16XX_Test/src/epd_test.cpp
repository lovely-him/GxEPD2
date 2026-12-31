// Port of the ssd16xx_epaper esp32s3_epaper_test suite to the GxEPD2 SSD16xx driver.
#include "epd_test.h"

#if defined(ESP32)
#include <esp_partition.h>
#endif
#include <stdlib.h>
#include <string.h>

using GxEPD2_SSD16XX::RefreshMode;
using GxEPD2_SSD16XX::Status;

static const char* TAG = "test";
#define HOLD_MS 1200
#define DRAIN_MAX 40
#define GRID_COLS 4
#define GRID_ROWS 8
#define WHITE_STEPS 16
#define BLACK_STEPS 16
#define MIX_FRAMES 40
#define SWEEP_STEPS 12
#define STEP_DELAY 80

static const uint8_t LVL_K = 0;
static const uint8_t LVL_D = 1;
static const uint8_t LVL_L = 2;
static const uint8_t LVL_W = 3;

static inline bool is_otp(RefreshMode mode) {
  return mode == RefreshMode::FullOtp || mode == RefreshMode::PartialOtp;
}

static void wait_ms(int ms) {
  if (ms > 0) delay((uint32_t)ms);
}

static inline uint32_t us_elapsed(uint32_t start, uint32_t now) {
#if defined(ARDUINO_ARCH_NRF52) || defined(NRF52_SERIES)
  if (dwt_enabled() && now < start) {
    return now + 0x04000000UL - start;
  }
#endif
  return now - start;
}

#if GXEPD2_SSD16XX_1BPP
static inline void put_px(uint8_t* row, int x, uint8_t level) {
  const uint8_t bit = (uint8_t)(0x80u >> (x & 7));
  if (level == LVL_W) {
    row[x >> 3] |= bit;
  } else {
    row[x >> 3] &= (uint8_t)~bit;
  }
}

static inline unsigned get_px(const uint8_t* row, int x) {
  return (row[x >> 3] & (uint8_t)(0x80u >> (x & 7))) != 0u ? (unsigned)LVL_W
                                                               : (unsigned)LVL_K;
}
#else
static inline void put_px(uint8_t* row, int x, uint8_t level) {
  const unsigned sh = 6u - 2u * (unsigned)(x & 3);
  row[x >> 2] = (uint8_t)((row[x >> 2] & ~(3u << sh)) | ((level & 3u) << sh));
}

static inline unsigned get_px(const uint8_t* row, int x) {
  return (unsigned)((row[x >> 2] >> (6u - 2u * (unsigned)(x & 3))) & 3u);
}
#endif

static void fill(epd_test_t* t, uint8_t level) {
#if GXEPD2_SSD16XX_1BPP
  memset(t->canvas, level == LVL_W ? 0xFF : 0x00, t->canvas_bytes);
#else
  memset(t->canvas, (uint8_t)((level & 3u) * 0x55u), t->canvas_bytes);
#endif
}

static void rect(epd_test_t* t, int x, int y, int rw, int rh, uint8_t level) {
  if (x < 0) { rw += x; x = 0; }
  if (y < 0) { rh += y; y = 0; }
  if (x + rw > t->width) rw = t->width - x;
  if (y + rh > t->height) rh = t->height - y;
  if (rw <= 0 || rh <= 0) return;
  const int x1 = x + rw;
  for (int yy = y; yy < y + rh; yy++) {
#if GXEPD2_SSD16XX_1BPP
    uint8_t* row = t->canvas + (size_t)yy * t->stride;
    for (int xx = x; xx < x1; xx++) put_px(row, xx, level);
#else
    const uint8_t v = (uint8_t)((level & 3u) * 0x55u);
    uint8_t* row = t->canvas + (size_t)yy * t->stride_level;
    int xx = x;
    while (xx < x1 && (xx & 3)) put_px(row, xx++, level);
    for (; xx + 4 <= x1; xx += 4) row[xx >> 2] = v;
    while (xx < x1) put_px(row, xx++, level);
#endif
  }
}

#if EPD_TEST_FULL || EPD_TEST_OTP || EPD_TEST_PARTIAL || EPD_TEST_BENCH
static void orient(epd_test_t* t, uint8_t bg, uint8_t fg) {
  fill(t, bg);
  const int a = t->width / 8 > 8 ? t->width / 8 : 8;
  const int b = t->height / 20 > 6 ? t->height / 20 : 6;
  rect(t, 0, 0, a, a, fg);
  rect(t, 0, t->height - b, a * 2, b, fg);
}
#endif

static Status draw(epd_test_t* t) {
#if GXEPD2_SSD16XX_1BPP
  if (!t->dev->isReady()) return Status::InvalidState;
  t->dev->writeImage(t->canvas, 0, 0, t->width, t->height, false, false, false);
  return Status::Ok;
#else
  return t->dev->writeLevelBitmap(t->canvas, t->canvas_bytes);
#endif
}

static bool full(epd_test_t* t, RefreshMode mode) {
  return t->dev->refreshStep(mode, true, nullptr) == Status::Ok;
}

static int drain(epd_test_t* t, RefreshMode mode) {
  int n = 0;
  bool more = false;
  do {
    if (t->dev->refreshStep(mode, true, &more) != Status::Ok) return -1;
    n++;
  } while (more && n < DRAIN_MAX);
  return n;
}

#if EPD_TEST_GRAY
static void drain_log(epd_test_t* t, RefreshMode mode, const char* name) {
  const uint32_t t0 = millis();
  const int n = drain(t, mode);
  const uint32_t dt = (uint32_t)(millis() - t0);
  epd_log_i(TAG, "%s: %d frames, %lu ms", name, n, (unsigned long)dt);
}
#endif

#if EPD_TEST_FULL || EPD_TEST_OTP
static void full_phase(epd_test_t* t, RefreshMode mode) {
  epd_log_i(TAG, "== FULL %s", is_otp(mode) ? "OTP" : "custom");
  fill(t, LVL_W);
  if (draw(t) != Status::Ok || !full(t, mode)) return;
  wait_ms(HOLD_MS);
  fill(t, LVL_K);
  if (draw(t) != Status::Ok || !full(t, mode)) return;
  wait_ms(HOLD_MS);
  orient(t, LVL_W, LVL_K);
  if (draw(t) != Status::Ok || !full(t, mode)) return;
  wait_ms(HOLD_MS);
}
#endif

#if EPD_TEST_PARTIAL || EPD_TEST_OTP || EPD_TEST_BENCH
typedef struct { int x, y, dx, dy, side; } mover_t;
static void mover_init(const epd_test_t* t, mover_t* m, int side) {
  m->side = side;
  m->x = t->width / 8 + side;
  m->y = t->height / 8 + side;
  m->dx = side / 4 ? side / 4 : 1;
  m->dy = side / 5 ? side / 5 : 1;
}
static void mover_step(epd_test_t* t, mover_t* m) {
  const int mx = t->width / 8, my = t->height / 8;
  rect(t, m->x, m->y, m->side, m->side, LVL_W);
  m->x += m->dx;
  m->y += m->dy;
  if (m->x < mx || m->x > t->width - mx - m->side) { m->dx = -m->dx; m->x += 2 * m->dx; }
  if (m->y < my || m->y > t->height - my - m->side) { m->dy = -m->dy; m->y += 2 * m->dy; }
  rect(t, m->x, m->y, m->side, m->side, LVL_K);
}
#endif

#if EPD_TEST_PARTIAL || EPD_TEST_OTP
static void grid_cell(const epd_test_t* t, int i, int* x, int* y, int* cw, int* ch) {
  const int gap = t->width / 50 > 2 ? t->width / 50 : 2;
  const int gx = t->width / 14;
  int gy = t->height / 10;
  const int top = t->width / 8 + gap, bottom = t->height / 20 + gap;
  if (gy < top) gy = top;
  *cw = (t->width - 2 * gx - (GRID_COLS - 1) * gap) / GRID_COLS;
  *ch = (t->height - gy - bottom - (GRID_ROWS - 1) * gap) / GRID_ROWS;
  *x = gx + (i % GRID_COLS) * (*cw + gap);
  *y = gy + (i / GRID_COLS) * (*ch + gap);
}
static void write_phase(epd_test_t* t, RefreshMode mode, bool white) {
  const RefreshMode fm = is_otp(mode) ? RefreshMode::FullOtp : RefreshMode::Full;
  const int steps = white ? WHITE_STEPS : BLACK_STEPS;
  const uint8_t bg = white ? LVL_K : LVL_W;
  const uint8_t fg = white ? LVL_W : LVL_K;
  epd_log_i(TAG, "== %s write %d cells", white ? "WHITE" : "BLACK", steps);
  orient(t, bg, fg);
  if (draw(t) != Status::Ok || !full(t, fm)) return;
  wait_ms(500);
  uint32_t last = t->dev->partialChanges();
  for (int i = 0; i < steps && i < GRID_COLS * GRID_ROWS; i++) {
    int x, y, cw, ch;
    grid_cell(t, i, &x, &y, &cw, &ch);
    rect(t, x, y, cw, ch, fg);
    if (draw(t) != Status::Ok) return;
    const int n = drain(t, mode);
    const uint32_t now = t->dev->partialChanges();
    epd_log_i(TAG, "  %d/%d changed=%u/%d f=%d", i + 1, steps, (unsigned)(now - last),
              cw * ch, n);
    last = now;
    wait_ms(STEP_DELAY);
  }
}
#endif

#if EPD_TEST_PARTIAL || EPD_TEST_OTP
static void sweep_phase(epd_test_t* t, RefreshMode mode) {
  const RefreshMode fm = is_otp(mode) ? RefreshMode::FullOtp : RefreshMode::Full;
  const int x0 = t->width / 16, x1 = t->width - t->width / 16;
  const int y0 = t->height / 6, y1 = t->height - t->height / 6;
  epd_log_i(TAG, "== SWEEP %d strips", SWEEP_STEPS);
  orient(t, LVL_K, LVL_W);
  if (draw(t) != Status::Ok || !full(t, fm)) return;
  wait_ms(500);
  for (int dir = 0; dir < 2; dir++) {
    const uint8_t level = dir ? LVL_K : LVL_W;
    for (int i = 0; i < SWEEP_STEPS; i++) {
      const int ya = y0 + (y1 - y0) * i / SWEEP_STEPS;
      const int yb = y0 + (y1 - y0) * (i + 1) / SWEEP_STEPS;
      rect(t, x0, ya, x1 - x0, yb - ya, level);
      if (draw(t) != Status::Ok || drain(t, mode) < 0) return;
      wait_ms(STEP_DELAY);
    }
  }
}
#endif

#if EPD_TEST_PARTIAL || EPD_TEST_OTP || EPD_TEST_BENCH
static void run_motion(epd_test_t* t, RefreshMode mode, int frames, bool bench) {
  if (frames <= 0) return;
  const char* tag = bench ? "BENCH" : "MIX";
  const RefreshMode fm = is_otp(mode) ? RefreshMode::FullOtp : RefreshMode::Full;
  epd_log_i(TAG, "== %s %d frames", tag, frames);
  if (bench) {
    fill(t, LVL_W);
    const int step = t->width / 10 > 16 ? t->width / 10 : 16;
    for (int x = 0; x < t->width; x += step) rect(t, x, 0, 1, t->height, LVL_K);
    for (int y = 0; y < t->height; y += step) rect(t, 0, y, t->width, 1, LVL_K);
  } else {
    orient(t, LVL_W, LVL_K);
  }
  if (draw(t) != Status::Ok || !full(t, fm)) return;
  wait_ms(500);
  mover_t m;
  const int side = t->width / 12 > 8 ? t->width / 12 : 8;
  mover_init(t, &m, side);
  rect(t, m.x, m.y, side, side, LVL_K);
  if (draw(t) != Status::Ok || drain(t, mode) < 0) return;
  if (!bench) wait_ms(STEP_DELAY);
  int done = 0;
  uint32_t draw_us = 0, refresh_us = 0;
  const uint32_t t0 = millis();
  for (int n = 0; n < frames; n++) {
    mover_step(t, &m);
    const uint32_t a = micros();
    Status err = draw(t);
    const uint32_t b = micros();
    if (err == Status::Ok) err = t->dev->refreshStep(mode, false, nullptr);
    const uint32_t c = micros();
    if (err != Status::Ok) {
      epd_log_i(TAG, "%s %d: error %u", tag, n, (unsigned)err);
      break;
    }
    draw_us += us_elapsed(a, b);
    refresh_us += us_elapsed(b, c);
    done++;
    if (!bench) wait_ms(STEP_DELAY);
  }
  const uint32_t dt = (uint32_t)(millis() - t0);
  epd_log_i(TAG, "%s %d/%d: %lu ms, %.2f FPS, draw=%lu us, refresh=%lu us", tag, done,
            frames, (unsigned long)dt,
            dt > 0 ? (double)done * 1000.0 / (double)dt : 0.0,
            done > 0 ? (unsigned long)(draw_us / (uint32_t)done) : 0UL,
            done > 0 ? (unsigned long)(refresh_us / (uint32_t)done) : 0UL);
  if (bench) t->dev->probeDump();
  drain(t, mode);
}
#endif

#if EPD_TEST_PARTIAL || EPD_TEST_OTP
static void static_partial(epd_test_t* t, RefreshMode mode) {
  epd_log_i(TAG, "== PARTIAL %s static", is_otp(mode) ? "OTP" : "custom");
  write_phase(t, mode, true);
  wait_ms(1000);
  write_phase(t, mode, false);
}
#endif

#if EPD_TEST_BENCH
static bool async_prepare(epd_test_t* t) {
  fill(t, LVL_W);
  if (draw(t) != Status::Ok || !full(t, RefreshMode::FullOtp)) return false;
  wait_ms(200);
  const int rw = t->width / 3 > 8 ? t->width / 3 : 8;
  const int rh = t->height / 4 > 8 ? t->height / 4 : 8;
  rect(t, t->width / 4, t->height / 3, rw, rh, LVL_K);
  return draw(t) == Status::Ok;
}

static bool async_more_loop(epd_test_t* t, bool wait, int* steps_out) {
  bool more = false;
  int steps = 0;
  Status st = Status::Ok;
  do {
    st = t->dev->refreshStep(RefreshMode::Partial, wait, &more);
    steps++;
  } while (st == Status::Ok && more && steps < 200);
  *steps_out = steps;
  return st == Status::Ok && !more;
}

static void async_more_phase(epd_test_t* t) {
  epd_log_i(TAG, "== ASYNC wait=false/more");
  if (!async_prepare(t)) {
    epd_log_i(TAG, "ASYNC prepare FAILED");
    return;
  }
  int steps_async = 0;
  const bool ok_async = async_more_loop(t, false, &steps_async);
  epd_log_i(TAG, "ASYNC wait=false: steps=%d more=%d", steps_async, ok_async ? 0 : 1);
  if (!ok_async) {
    epd_log_i(TAG, "ASYNC wait=false FAILED");
    return;
  }

  // The wait=false loop ended with panel BUSY possibly pending. This next
  // plane-writing full refresh must consume that pending wait before writing.
  fill(t, LVL_W);
  if (draw(t) != Status::Ok || !full(t, RefreshMode::FullOtp)) {
    epd_log_i(TAG, "ASYNC lazy-wait restore FAILED");
    return;
  }
  wait_ms(200);

  // Same refresh with wait=true must produce the same progress step count.
  const int rw = t->width / 3 > 8 ? t->width / 3 : 8;
  const int rh = t->height / 4 > 8 ? t->height / 4 : 8;
  rect(t, t->width / 4, t->height / 3, rw, rh, LVL_K);
  if (draw(t) != Status::Ok) {
    epd_log_i(TAG, "ASYNC wait=true draw FAILED");
    return;
  }
  int steps_wait = 0;
  const bool ok_wait = async_more_loop(t, true, &steps_wait);
  epd_log_i(TAG, "ASYNC wait=true: steps=%d more=%d", steps_wait, ok_wait ? 0 : 1);

  // Leave a wait=false activation pending with the engine already idle, then
  // verify drain() explicitly consumes that panel wait before returning.
  rect(t, 0, 0, rw, rh, LVL_K);
  int steps_drain = 0;
  const bool ok_drain_async =
      (draw(t) == Status::Ok) && async_more_loop(t, false, &steps_drain);
  const Status drain_st =
      ok_drain_async ? t->dev->drain(RefreshMode::Partial) : Status::InvalidState;
  epd_log_i(TAG, "ASYNC drain pending: %s steps=%d",
            drain_st == Status::Ok ? "PASS" : "FAIL", steps_drain);

  const bool pass = ok_wait && steps_async == steps_wait && drain_st == Status::Ok;
  epd_log_i(TAG, "ASYNC result: %s (async=%d wait=%d)", pass ? "PASS" : "FAIL",
            steps_async, steps_wait);
}

static void dynamic_phase(epd_test_t* t) {
  epd_log_i(TAG, "== DYNAMIC");
  run_motion(t, RefreshMode::Partial, MIX_FRAMES, false);
  wait_ms(1000);
  run_motion(t, RefreshMode::Partial, 200, true);
  async_more_phase(t);
}
#endif

#if EPD_TEST_VIDEO
static void video_phase(epd_test_t* t, const epd_test_video_t* v) {
  if (v == NULL || v->partition == NULL || v->frames == 0) return;
  const char* name = v->name ? v->name : v->partition;
#if defined(ESP32)
  const esp_partition_t* part = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, v->partition);
  if (part == NULL || part->size < (size_t)v->frames * t->canvas_bytes) {
    epd_log_i(TAG, "%s skipped: %s", name, v->partition);
    return;
  }
  epd_log_i(TAG, "== %s (%u levels): %u frames @ %u fps", name, v->levels, v->frames, v->fps);
  const uint32_t t0 = millis();
  unsigned done = 0;
  for (; done < v->frames; done++) {
    esp_err_t err = esp_partition_read(part, (size_t)done * t->canvas_bytes, t->canvas,
                                       t->canvas_bytes);
    if (err == ESP_OK) err = (draw(t) == Status::Ok) ? ESP_OK : ESP_FAIL;
    if (err == ESP_OK)
      err = (t->dev->refreshStep(RefreshMode::Partial, false, nullptr) == Status::Ok) ? ESP_OK
                                                                                      : ESP_FAIL;
    if (err != ESP_OK) {
      epd_log_i(TAG, "%s %u: error", name, done);
      break;
    }
    if ((done + 1u) % 200u == 0u) epd_log_i(TAG, "%s %u/%u", name, done + 1u, v->frames);
  }
  const uint32_t dt = (uint32_t)(millis() - t0);
  epd_log_i(TAG, "%s %u/%u: %lu ms, %.2f FPS", name, done, v->frames, (unsigned long)dt,
            dt > 0 ? (double)done * 1000.0 / (double)dt : 0.0);
  drain(t, RefreshMode::Partial);
#else
  epd_log_i(TAG, "%s skipped: %s", name, v->partition);
#endif
}
#endif

#if EPD_TEST_GRAY
static void draw_bars(epd_test_t* t, bool horizontal) {
  fill(t, LVL_K);
  for (int i = 1; i < 4; i++) {
    if (horizontal) {
      const int a = i * t->height / 4, b = (i + 1) * t->height / 4;
      rect(t, 0, a, t->width, b - a, (uint8_t)i);
    } else {
      const int a = i * t->width / 4, b = (i + 1) * t->width / 4;
      rect(t, a, 0, b - a, t->height, (uint8_t)i);
    }
  }
}

static void mirror(epd_test_t* t, const uint8_t* src) {
  memset(t->canvas, 0, t->canvas_bytes);
  for (int y = 0; y < t->height; y++) {
    const uint8_t* s = src + (size_t)y * t->stride_level;
    uint8_t* d = t->canvas + (size_t)y * t->stride_level;
    for (int x = 0; x < t->width / 2; x++) {
      const unsigned lv = get_px(s, x);
      put_px(d, x, (uint8_t)lv);
      put_px(d, t->width - 1 - x, (uint8_t)lv);
    }
  }
}

static void gray_show(epd_test_t* t, uint8_t base, bool split, bool horizontal, bool image,
                      const uint8_t* img, const char* name) {
  epd_log_i(TAG, "== %s", name);
  if (split) {
    fill(t, LVL_K);
    rect(t, t->width / 2, 0, t->width - t->width / 2, t->height, LVL_W);
  } else {
    fill(t, base);
  }
  if (draw(t) != Status::Ok || !full(t, RefreshMode::Full)) return;
  wait_ms(HOLD_MS);
  if (image) {
    if (split) mirror(t, img);
    else memcpy(t->canvas, img, t->canvas_bytes);
  } else {
    draw_bars(t, horizontal);
  }
  if (draw(t) != Status::Ok) return;
  drain_log(t, RefreshMode::Partial, name);
  wait_ms(HOLD_MS);
}

static void gray_phase(epd_test_t* t, const epd_test_assets_t* a) {
  gray_show(t, LVL_W, false, false, false, NULL, "GRAY W->levels");
  gray_show(t, LVL_K, false, false, false, NULL, "GRAY K->levels");
  gray_show(t, 0, true, true, false, NULL, "GRAY split bars");
  if (a != NULL && a->gray_image != NULL) {
    if (a->gray_w == t->width && a->gray_h == t->height && a->gray_bytes == t->canvas_bytes) {
      gray_show(t, LVL_K, false, false, true, a->gray_image, "GRAY K->image");
      gray_show(t, LVL_W, false, false, true, a->gray_image, "GRAY W->image");
      gray_show(t, 0, true, true, true, a->gray_image, "GRAY split image");
    } else {
      epd_log_i(TAG, "gray image size mismatch");
    }
  }
}
#endif

#if EPD_TEST_CALIB
static void mask_rect(uint8_t* mask, int stride, int x0, int x1, int y0, int y1) {
  for (int y = y0; y < y1; y++) {
    uint8_t* row = mask + (size_t)y * stride;
    for (int x = x0; x < x1; x++) row[x >> 3] |= (uint8_t)(0x80u >> (x & 7u));
  }
}

static void calib_phase(epd_test_t* t) {
  const int stride = t->stride;
  const size_t bytes = (size_t)stride * t->height;
  const int aw = t->width / 2, ah = t->height / 2;
  const int ax = (t->width - aw) / 2, ay = (t->height - ah) / 2;
  uint8_t* black = (uint8_t*)malloc(bytes);
  uint8_t* white = (uint8_t*)malloc(bytes);
  if (black == NULL || white == NULL) goto out;
  epd_log_i(TAG, "== CAL1");
  fill(t, LVL_W);
  if (draw(t) != Status::Ok || !full(t, RefreshMode::Full)) goto out;
  wait_ms(HOLD_MS);
  for (int pass = 1; pass <= 4; pass++) {
    const bool push_black = (pass == 1 || pass == 3);
    for (int j = 1; j <= 4; j++) {
      memset(black, 0, bytes);
      memset(white, 0, bytes);
      uint8_t* mask = push_black ? black : white;
      for (int k = j; k <= 4; k++)
        mask_rect(mask, stride, ax + (k - 1) * aw / 4, ax + k * aw / 4, ay, ay + ah);
      epd_log_i(TAG, "CAL1 p%d %s %d", pass, push_black ? "B" : "W", j);
      if (t->dev->calibPush(black, white) != Status::Ok) goto out;
      wait_ms(HOLD_MS);
    }
  }
  memset(black, 0, bytes);
  memset(white, 0, bytes);
  mask_rect(white, stride, 0, t->width, 0, ay);
  mask_rect(white, stride, 0, t->width, ay + ah, t->height);
  mask_rect(white, stride, 0, ax, ay, ay + ah);
  mask_rect(white, stride, ax + aw, t->width, ay, ay + ah);
  epd_log_i(TAG, "CAL1b outside W");
  if (t->dev->calibPush(black, white) == Status::Ok) wait_ms(HOLD_MS);
out:
  free(black);
  free(white);
}
#endif

bool epd_test_init(epd_test_t* t, GxEPD2_SSD16XX_Driver* dev) {
  if (t == NULL || dev == NULL) return false;
  memset(t, 0, sizeof(*t));
  t->dev = dev;
  t->width = dev->canvasWidth();
  t->height = dev->canvasHeight();
  t->stride = (t->width + 7) / 8;
#if GXEPD2_SSD16XX_1BPP
  t->stride_level = 0;
  t->canvas_bytes = (size_t)t->stride * (size_t)t->height;
#else
  t->stride_level = (t->width + 3) / 4;
  t->canvas_bytes = (size_t)t->stride_level * (size_t)t->height;
#endif
  t->canvas = (uint8_t*)malloc(t->canvas_bytes);
  return t->canvas != NULL;
}

void epd_test_free(epd_test_t* t) {
  if (t == NULL) return;
  free(t->canvas);
  memset(t, 0, sizeof(*t));
}

void epd_test_run_all(epd_test_t* t, const epd_test_assets_t* assets) {
  if (t == NULL || t->dev == NULL || t->canvas == NULL) return;
  (void)assets;
#if EPD_TEST_OTP
  full_phase(t, RefreshMode::FullOtp);
  static_partial(t, RefreshMode::PartialOtp);
  sweep_phase(t, RefreshMode::PartialOtp);
  epd_log_i(TAG, "== partial_changes : %u ==", (unsigned)t->dev->partialChanges());
#endif
#if EPD_TEST_FULL
  full_phase(t, RefreshMode::Full);
#endif
#if EPD_TEST_PARTIAL
  static_partial(t, RefreshMode::Partial);
  sweep_phase(t, RefreshMode::Partial);
#endif
#if EPD_TEST_BENCH
  dynamic_phase(t);
#endif
#if EPD_TEST_GRAY
  gray_phase(t, assets);
#endif
#if EPD_TEST_VIDEO
  if (assets != NULL && assets->video_count > 0) {
    for (int i = 0; i < assets->video_count; i++) {
      fill(t, LVL_W);
      if (draw(t) == Status::Ok && full(t, RefreshMode::Full)) {
        wait_ms(HOLD_MS);
        video_phase(t, &assets->videos[i]);
      }
    }
  } else {
    epd_log_i(TAG, "VIDEO skipped: no asset");
  }
#endif
#if EPD_TEST_CALIB
  calib_phase(t);
#endif
  t->dev->probeDump();
}
