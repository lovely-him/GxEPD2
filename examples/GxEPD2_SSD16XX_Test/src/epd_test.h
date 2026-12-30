#ifndef _EPD_TEST_H_
#define _EPD_TEST_H_

#include <Arduino.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "GxEPD2_SSD16XX.h"
#include "epd_test_config.h"

struct epd_test_t {
  GxEPD2_SSD16XX_Driver* dev;
  int width, height, stride, stride_level;
  size_t canvas_bytes;
  uint8_t* canvas;
};

#define EPD_TEST_MAX_VIDEOS 4
typedef struct {
  const char* name;
  const char* partition;
  unsigned fps, frames;
  uint8_t levels;
} epd_test_video_t;

typedef struct {
  const uint8_t* gray_image;
  int gray_w, gray_h;
  size_t gray_bytes;
  epd_test_video_t videos[EPD_TEST_MAX_VIDEOS];
  int video_count;
} epd_test_assets_t;

#define EPD_TEST_SET_IMAGE(a, img, m) do { \
  (a)->gray_image = (img); \
  (a)->gray_w = m##_WIDTH; \
  (a)->gray_h = m##_HEIGHT; \
  (a)->gray_bytes = m##_BYTES; \
} while (0)

#define EPD_TEST_ADD_VIDEO(a, t, tag, part, m, lv) do { \
  if (m##_WIDTH == (t)->width && m##_HEIGHT == (t)->height && \
      (a)->video_count < EPD_TEST_MAX_VIDEOS) { \
    epd_test_video_t* v = &(a)->videos[(a)->video_count++]; \
    v->name = (tag); \
    v->partition = (part); \
    v->fps = m##_FPS; \
    v->frames = m##_FRAME_COUNT; \
    v->levels = (lv); \
  } \
} while (0)

inline void epd_log_i(const char* tag, const char* fmt, ...) {
  char buf[224];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  char line[256];
  snprintf(line, sizeof(line), "I (%lu) %s: %s\n", (unsigned long)millis(), tag, buf);
  Serial.print(line);
}

bool epd_test_init(epd_test_t* t, GxEPD2_SSD16XX_Driver* dev);
void epd_test_free(epd_test_t* t);
void epd_test_run_all(epd_test_t* t, const epd_test_assets_t* assets);

#endif  // _EPD_TEST_H_
