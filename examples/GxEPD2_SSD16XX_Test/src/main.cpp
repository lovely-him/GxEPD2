// GxEPD2 SSD16xx full test example (PIO / Arduino framework).
// Port of examples/esp32s3_epaper_test from the ESP-IDF ssd16xx_epaper component.
// Supports ESP32-S3 and nRF52840 (nodara) hardware platforms.

#include <Arduino.h>
#include <SPI.h>

#include "epd_test.h"
#include "epd_test_config.h"

#if EPD_PANEL_GDEY0154D67
#include "epd/GxEPD2_154_D67.h"
#define EXAMPLE_PANEL_NAME "GDEY0154D67"
static const char* TAG = "gdey";
#else
#include "epd/GxEPD2_213_B74.h"
#define EXAMPLE_PANEL_NAME "GDEM0213B74WT"
static const char* TAG = "gdem";
#endif

#if defined(NRF52840_XXAA) && defined(ARDUINO_NODARA)
#define EPD_PLATFORM_NRF52840 1
#include <delay.h>  // dwt_enable()
#else
#define EPD_PLATFORM_NRF52840 0
#endif

#if EPD_PLATFORM_NRF52840
// nodara variant: SPI1 = SPIM2, e-ink pins from variants/nrf52840/nodara/variant.h
#define EPD_SPI SPI1
static const int PIN_EPD_BUSY = PIN_EINK_BUSY;
static const int PIN_EPD_RST = PIN_EINK_RES;
static const int PIN_EPD_DC = PIN_EINK_DC;
static const int PIN_EPD_CS = PIN_EINK_CS;
#else
// ESP32-S3 wiring (epd_config preset EPD_CONFIG_ESP32S3_GDEY0154)
#define EPD_SPI SPI
static const int PIN_EPD_BUSY = 3;
static const int PIN_EPD_RST = 46;
static const int PIN_EPD_DC = 9;
static const int PIN_EPD_CS = 10;
static const int PIN_SCLK = 11;
static const int PIN_MOSI = 12;
#endif

#if !GXEPD2_SSD16XX_1BPP
#if defined(__has_include)
#if __has_include("gray_image.h")
#include "gray_image.h"
#define HAVE_GRAY_IMAGE 1
#endif
#if EPD_TEST_VIDEO
#if __has_include("video_bw_info.h")
#include "video_bw_info.h"
#define HAVE_VIDEO_BW 1
#endif
#if __has_include("video_gray_info.h")
#include "video_gray_info.h"
#define HAVE_VIDEO_GRAY 1
#endif
#endif
#endif
#endif

void setup() {
  Serial.begin(115200);
  delay(100);

#if EPD_PLATFORM_NRF52840
  // Reference elink_gdem0213b74: PIN_EINK_PWR is active LOW, allow rail to settle.
  pinMode(PIN_EINK_PWR, OUTPUT);
  digitalWrite(PIN_EINK_PWR, LOW);
  delay(100);
  // Enable DWT cycle counter so micros() has microsecond resolution for probe/BENCH.
  dwt_enable();
#else
  SPI.begin(PIN_SCLK, -1, PIN_MOSI, -1);
#endif

#if EPD_PANEL_GDEY0154D67
  static GxEPD2_154_D67 epd(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY, EPD_SPI);
#else
  static GxEPD2_213_B74 epd(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY, EPD_SPI);
#endif

  epd.init(0);
  epd_test_t test;
  if (!epd_test_init(&test, &epd)) {
    epd_log_i(TAG, "init failed");
    return;
  }

  epd_test_assets_t a = {0};
#if !GXEPD2_SSD16XX_1BPP
#if defined(HAVE_GRAY_IMAGE)
  EPD_TEST_SET_IMAGE(&a, gray_image, GRAY_IMAGE);
#endif
#if defined(HAVE_VIDEO_BW)
  EPD_TEST_ADD_VIDEO(&a, &test, "VIDEO[2]", "video_bw", VIDEO_BW, 2);
#endif
#if defined(HAVE_VIDEO_GRAY)
  EPD_TEST_ADD_VIDEO(&a, &test, "VIDEO[4]", "video_gray", VIDEO_GRAY, 4);
#endif
#endif

  epd_test_run_all(&test, &a);
  epd_test_free(&test);

#if EPD_PLATFORM_NRF52840
  // Reference power-off sequence: controller off/deep sleep, release SPI,
  // drive panel pins low to avoid ESD back-powering, then remove rail power.
  epd.hibernate();
  EPD_SPI.end();
  pinMode(PIN_EINK_CS, OUTPUT);
  digitalWrite(PIN_EINK_CS, LOW);
  pinMode(PIN_EINK_DC, OUTPUT);
  digitalWrite(PIN_EINK_DC, LOW);
  pinMode(PIN_EINK_RES, OUTPUT);
  digitalWrite(PIN_EINK_RES, LOW);
  pinMode(PIN_EINK_BUSY, OUTPUT);
  digitalWrite(PIN_EINK_BUSY, LOW);
  pinMode(PIN_EINK_SCK, OUTPUT);
  digitalWrite(PIN_EINK_SCK, LOW);
  pinMode(PIN_EINK_MOSI, OUTPUT);
  digitalWrite(PIN_EINK_MOSI, LOW);
  pinMode(PIN_EINK_PWR, OUTPUT);
  digitalWrite(PIN_EINK_PWR, HIGH);
#endif

  epd_log_i(TAG, "== CAPTURE DONE ==");
  Serial.flush();
}

void loop() { delay(10000); }
