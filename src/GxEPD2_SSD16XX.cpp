// GxEPD2_SSD16XX_Driver implementation: bridges the legacy GxEPD2_EPD 1bpp
// interface and the portable SSD16xx extension API.

#include "GxEPD2_SSD16XX.h"

#include <string.h>

#if defined(__AVR) || defined(ESP8266) || defined(ESP32)
#include <pgmspace.h>
#else
#include <avr/pgmspace.h>
#endif

#include "ssd16xx/ssd16xx_device.h"

using GxEPD2_SSD16XX::PanelId;
using GxEPD2_SSD16XX::RefreshMode;
using GxEPD2_SSD16XX::Status;
using gxepd2_ssd16xx::Device;
using gxepd2_ssd16xx::PanelDesc;

GxEPD2_SSD16XX_Driver::GxEPD2_SSD16XX_Driver(int8_t cs, int8_t dc, int8_t rst, int8_t busy,
                                             int8_t busy_level, uint32_t busy_timeout, uint16_t w,
                                             uint16_t h, GxEPD2::Panel p, bool c, bool pu,
                                             bool fpu, SPIClass& spi, PanelId panel_id)
    : GxEPD2_EPD(cs, dc, rst, busy, busy_level, busy_timeout, w, h, p, c, pu, fpu, spi),
      _device(nullptr),
      _panel_id(panel_id) {}

GxEPD2_SSD16XX_Driver::GxEPD2_SSD16XX_Driver(const GxEPD2_SSD16XX_Driver& other)
    : GxEPD2_EPD(other), _device(nullptr), _panel_id(other._panel_id) {}

GxEPD2_SSD16XX_Driver::~GxEPD2_SSD16XX_Driver() {
  delete _device;
  _device = nullptr;
}

void GxEPD2_SSD16XX_Driver::init(uint32_t serial_diag_bitrate) {
  init(serial_diag_bitrate, true, 20, false);
}

void GxEPD2_SSD16XX_Driver::init(uint32_t serial_diag_bitrate, bool initial,
                                 uint16_t reset_duration, bool pulldown_rst_mode) {
  GxEPD2_EPD::init(serial_diag_bitrate, initial, reset_duration, pulldown_rst_mode);
  allocateDevice();
  if (_device != nullptr) {
    _device->probeReset();
  }
}

void GxEPD2_SSD16XX_Driver::allocateDevice() {
  const PanelDesc& pd = (_panel_id == PanelId::GDEY0154D67)
                            ? gxepd2_ssd16xx::panel_gdey0154d67
                            : gxepd2_ssd16xx::panel_gdem0213b74wt;
  if (_device == nullptr) {
    _device = new Device(_spi, _cs, _dc, _rst, _busy, (uint8_t)((_busy_level == HIGH) ? HIGH : LOW),
                         pd);
  }
  if (_device != nullptr) {
    _device->allocate();
  }
}

bool GxEPD2_SSD16XX_Driver::ensureReady() {
  return (_device != nullptr) && _device->ready();
}

void GxEPD2_SSD16XX_Driver::fillCanvasByte(uint8_t value) {
  if (!ensureReady()) return;
  const unsigned width = _device->width();
  const unsigned height = _device->height();
  uint8_t* fb = _device->frameBuffer();

#if GXEPD2_SSD16XX_1BPP
  const unsigned stride = _device->stride();
  const unsigned rem = width & 7u;
  const uint8_t tail = rem != 0u ? (uint8_t)(0xFFu << (8u - rem)) : 0xFFu;
  for (unsigned y = 0; y < height; y++) {
    uint8_t* row = fb + (size_t)y * stride;
    memset(row, value, stride);
    row[stride - 1u] &= tail;
  }
  _device->markCanvasDirty();
#else
  const unsigned stride_level = _device->strideLevel();
  for (unsigned y = 0; y < height; y++) {
    uint8_t* row = fb + (size_t)y * stride_level;
    for (unsigned bx = 0; bx < stride_level; bx++) {
      uint8_t out = 0;
      for (unsigned k = 0; k < 4u; k++) {
        const unsigned x = bx * 4u + k;
        unsigned bit = 0;
        if (x < width) {
          bit = (unsigned)((value >> (7u - (x & 7u))) & 1u);
        }
        out |= (uint8_t)((bit ? 3u : 0u) << (6u - 2u * k));
      }
      row[bx] = out;
    }
  }
  _device->markCanvasDirty();
#endif
}

void GxEPD2_SSD16XX_Driver::mergeImage1bpp(const uint8_t* bitmap, int16_t x_part, int16_t y_part,
                                           int16_t w_bitmap, int16_t h_bitmap, int16_t x,
                                           int16_t y, int16_t w, int16_t h, bool invert,
                                           bool mirror_y, bool pgm) {
  if (!ensureReady() || bitmap == nullptr) return;
  if ((w_bitmap < 0) || (h_bitmap < 0) || (w < 0) || (h < 0)) return;
  if ((x_part < 0) || (x_part >= w_bitmap)) return;
  if ((y_part < 0) || (y_part >= h_bitmap)) return;

  if (_initial_write) {
    fillCanvasByte(0xFF);
    _initial_write = false;
  }

  const int screen_w = (int)_device->width();
  const int screen_h = (int)_device->height();
  uint8_t* fb = _device->frameBuffer();

  const int wb_bitmap = (w_bitmap + 7) / 8;
  int16_t src_x = x_part - (int16_t)(x_part % 8);
  int16_t wclamp = w_bitmap - src_x < w ? (int16_t)(w_bitmap - src_x) : w;
  int16_t hclamp = h_bitmap - y_part < h ? (int16_t)(h_bitmap - y_part) : h;
  if (wclamp <= 0 || hclamp <= 0) return;

  int16_t xa = x - (int16_t)(x % 8);
  const int16_t wbytes = (int16_t)((wclamp + 7) / 8);
  const int16_t wa = (int16_t)(wbytes * 8);

  const int16_t x1 = xa < 0 ? 0 : xa;
  const int16_t y1 = y < 0 ? 0 : y;
  int16_t w1 = (xa + wa < screen_w) ? wa : (int16_t)(screen_w - xa);
  int16_t h1 = (y1 + hclamp < screen_h) ? hclamp : (int16_t)(screen_h - y1);
  const int16_t dx = (int16_t)(x1 - xa);
  const int16_t dy = (int16_t)(y1 - y);
  w1 -= dx;
  h1 -= dy;
  if (w1 <= 0 || h1 <= 0) return;

  const int16_t out_bytes = (int16_t)((w1 + 7) / 8);
  bool touched = false;

#if GXEPD2_SSD16XX_1BPP
  const int stride = (int)_device->stride();
  for (int16_t i = 0; i < h1; i++) {
    const int16_t dest_y = (int16_t)(y1 + i);
    if (dest_y < 0 || dest_y >= screen_h) continue;
    uint8_t* dst_row = fb + (size_t)dest_y * stride;
    for (int16_t j = 0; j < out_bytes; j++) {
      int16_t idx;
      if (mirror_y) {
        idx = (int16_t)(src_x / 8 + j + dx / 8 +
                        (h_bitmap - 1 - (y_part + i + dy)) * wb_bitmap);
      } else {
        idx = (int16_t)(src_x / 8 + j + dx / 8 + (y_part + i + dy) * wb_bitmap);
      }
      uint8_t data;
      if (pgm) {
        data = pgm_read_byte(&bitmap[idx]);
      } else {
        data = bitmap[idx];
      }
      if (invert) data = (uint8_t)~data;

      const int16_t dest_x0 = (int16_t)(x1 + j * 8);
      if (dest_x0 >= screen_w) break;
      const int remaining = screen_w - (int)dest_x0;
      const int cols = remaining >= 8 ? 8 : remaining;
      const uint8_t valid = cols == 8 ? 0xFFu : (uint8_t)(0xFFu << (8 - cols));
      uint8_t* dst = dst_row + (dest_x0 >> 3);
      *dst = (uint8_t)((*dst & (uint8_t)~valid) | (data & valid));
      touched = true;
    }
  }
#else
  const int stride_level = (int)_device->strideLevel();
  for (int16_t i = 0; i < h1; i++) {
    const int16_t dest_y = (int16_t)(y1 + i);
    if (dest_y < 0 || dest_y >= screen_h) continue;
    for (int16_t j = 0; j < out_bytes; j++) {
      int16_t idx;
      if (mirror_y) {
        idx = (int16_t)(src_x / 8 + j + dx / 8 +
                        (h_bitmap - 1 - (y_part + i + dy)) * wb_bitmap);
      } else {
        idx = (int16_t)(src_x / 8 + j + dx / 8 + (y_part + i + dy) * wb_bitmap);
      }
      uint8_t data;
      if (pgm) {
        data = pgm_read_byte(&bitmap[idx]);
      } else {
        data = bitmap[idx];
      }
      if (invert) data = (uint8_t)~data;

      const int16_t dest_x0 = (int16_t)(x1 + j * 8);
      for (int k = 0; k < 8; k++) {
        const int16_t dest_x = (int16_t)(dest_x0 + k);
        if (dest_x >= screen_w) break;
        if (dest_x < 0) continue;
        const uint8_t bit = (uint8_t)(0x80u >> k);
        const unsigned level =
            (data & bit) ? gxepd2_ssd16xx::LEVEL_W : gxepd2_ssd16xx::LEVEL_K;
        uint8_t* cell = fb + (size_t)dest_y * stride_level + (dest_x >> 2);
        const unsigned shift = 6u - 2u * (unsigned)(dest_x & 3);
        *cell = (uint8_t)((*cell & ~(uint8_t)(3u << shift)) |
                          (uint8_t)((level & 3u) << shift));
        touched = true;
      }
    }
  }
#endif
  if (touched) _device->markCanvasDirty();
}

// ---- Legacy 1bpp API ------------------------------------------------------

void GxEPD2_SSD16XX_Driver::clearScreen(uint8_t value) {
  writeScreenBuffer(value);
  refresh(true);
  writeScreenBufferAgain(value);
}

void GxEPD2_SSD16XX_Driver::writeScreenBuffer(uint8_t value) {
  fillCanvasByte(value);
  _initial_write = false;
}

void GxEPD2_SSD16XX_Driver::writeScreenBufferAgain(uint8_t value) {
  fillCanvasByte(value);
  _initial_write = false;
}

void GxEPD2_SSD16XX_Driver::writeImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w,
                                       int16_t h, bool invert, bool mirror_y, bool pgm) {
  mergeImage1bpp(bitmap, 0, 0, w, h, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImageForFullRefresh(const uint8_t bitmap[], int16_t x,
                                                      int16_t y, int16_t w, int16_t h,
                                                      bool invert, bool mirror_y, bool pgm) {
  mergeImage1bpp(bitmap, 0, 0, w, h, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImageAgain(const uint8_t bitmap[], int16_t x, int16_t y,
                                            int16_t w, int16_t h, bool invert, bool mirror_y,
                                            bool pgm) {
  mergeImage1bpp(bitmap, 0, 0, w, h, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImagePart(const uint8_t bitmap[], int16_t x_part,
                                           int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                           int16_t x, int16_t y, int16_t w, int16_t h,
                                           bool invert, bool mirror_y, bool pgm) {
  mergeImage1bpp(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImagePartAgain(const uint8_t bitmap[], int16_t x_part,
                                                int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                                int16_t x, int16_t y, int16_t w, int16_t h,
                                                bool invert, bool mirror_y, bool pgm) {
  mergeImage1bpp(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImage(const uint8_t* black, const uint8_t* color, int16_t x,
                                       int16_t y, int16_t w, int16_t h, bool invert,
                                       bool mirror_y, bool pgm) {
  (void)color;
  if (black) writeImage(black, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeImagePart(const uint8_t* black, const uint8_t* color,
                                           int16_t x_part, int16_t y_part, int16_t w_bitmap,
                                           int16_t h_bitmap, int16_t x, int16_t y, int16_t w,
                                           int16_t h, bool invert, bool mirror_y, bool pgm) {
  (void)color;
  if (black)
    writeImagePart(black, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::writeNative(const uint8_t* data1, const uint8_t* data2, int16_t x,
                                        int16_t y, int16_t w, int16_t h, bool invert,
                                        bool mirror_y, bool pgm) {
  (void)data2;
  if (data1) writeImage(data1, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::drawImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w,
                                      int16_t h, bool invert, bool mirror_y, bool pgm) {
  writeImage(bitmap, x, y, w, h, invert, mirror_y, pgm);
  refresh(x, y, w, h);
  writeImageAgain(bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::drawImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part,
                                          int16_t w_bitmap, int16_t h_bitmap, int16_t x,
                                          int16_t y, int16_t w, int16_t h, bool invert,
                                          bool mirror_y, bool pgm) {
  writeImagePart(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
  refresh(x, y, w, h);
  writeImagePartAgain(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y,
                      pgm);
}

void GxEPD2_SSD16XX_Driver::drawImage(const uint8_t* black, const uint8_t* color, int16_t x,
                                      int16_t y, int16_t w, int16_t h, bool invert,
                                      bool mirror_y, bool pgm) {
  (void)color;
  if (black) drawImage(black, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::drawImagePart(const uint8_t* black, const uint8_t* color,
                                          int16_t x_part, int16_t y_part, int16_t w_bitmap,
                                          int16_t h_bitmap, int16_t x, int16_t y, int16_t w,
                                          int16_t h, bool invert, bool mirror_y, bool pgm) {
  (void)color;
  if (black)
    drawImagePart(black, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::drawNative(const uint8_t* data1, const uint8_t* data2, int16_t x,
                                       int16_t y, int16_t w, int16_t h, bool invert,
                                       bool mirror_y, bool pgm) {
  (void)data2;
  if (data1) drawImage(data1, x, y, w, h, invert, mirror_y, pgm);
}

void GxEPD2_SSD16XX_Driver::legacyFullRefresh() {
  if (!ensureReady()) return;
  (void)_device->refresh(RefreshMode::FullOtp, true, nullptr);
  _initial_refresh = false;
  _initial_write = false;
  _using_partial_mode = false;
}

void GxEPD2_SSD16XX_Driver::legacyPartialRefresh() {
  if (_initial_refresh) {
    legacyFullRefresh();
    return;
  }
  if (!ensureReady()) return;
  (void)_device->refresh(RefreshMode::PartialOtp, true, nullptr);
  _initial_write = false;
  _using_partial_mode = true;
}

void GxEPD2_SSD16XX_Driver::refresh(bool partial_update_mode) {
  if (partial_update_mode) {
    refresh(0, 0, (int16_t)WIDTH, (int16_t)HEIGHT);
  } else {
    legacyFullRefresh();
  }
}

void GxEPD2_SSD16XX_Driver::refresh(int16_t x, int16_t y, int16_t w, int16_t h) {
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  if (_initial_refresh) {
    legacyFullRefresh();
    return;
  }
  legacyPartialRefresh();
}

void GxEPD2_SSD16XX_Driver::powerOff() {
  if (ensureReady()) {
    (void)_device->powerOff();
  }
  _power_is_on = false;
  _using_partial_mode = false;
}

void GxEPD2_SSD16XX_Driver::hibernate() {
  powerOff();
  if (_rst >= 0 && ensureReady()) {
    (void)_device->sleep();
    _hibernating = true;
  }
}

// ---- Extension API --------------------------------------------------------

#if !GXEPD2_SSD16XX_1BPP
Status GxEPD2_SSD16XX_Driver::fillLevel(uint8_t level) {
  if (!ensureReady()) return Status::InvalidState;
  Status st = _device->fillLevel(level);
  if (st == Status::Ok) _initial_write = false;
  return st;
}

Status GxEPD2_SSD16XX_Driver::writeLevelBitmap(const uint8_t* buf, size_t len) {
  if (!ensureReady()) return Status::InvalidState;
  Status st = _device->writeLevelBitmap(buf, len);
  if (st == Status::Ok) _initial_write = false;
  return st;
}
#endif

Status GxEPD2_SSD16XX_Driver::refreshStep(RefreshMode mode, bool wait, bool* more) {
  if (!ensureReady()) return Status::InvalidState;
  Status st = _device->refresh(mode, wait, more);
  if (st == Status::Ok) {
    _initial_refresh = false;
    _initial_write = false;
    _using_partial_mode =
        (mode == RefreshMode::Partial || mode == RefreshMode::PartialOtp);
  }
  return st;
}

Status GxEPD2_SSD16XX_Driver::drain(RefreshMode mode) {
  if (!ensureReady()) return Status::InvalidState;
  bool more = false;
  int guard = 0;
  Status st;
  do {
    st = refreshStep(mode, true, &more);
    if (st != Status::Ok) return st;
    if (++guard > 1000) return Status::Timeout;
  } while (more);
  // drain() is an explicit synchronization helper: consume a panel activation
  // left pending by an earlier wait=false call even when progress was already
  // idle (no frame issued by the last refreshStep).
  return _device->wait();
}

#if !GXEPD2_SSD16XX_1BPP
Status GxEPD2_SSD16XX_Driver::calibPush(const uint8_t* black_mask, const uint8_t* white_mask) {
  if (!ensureReady()) return Status::InvalidState;
  Status st = _device->calibPush(black_mask, white_mask);
  if (st == Status::Ok) {
    _initial_write = false;
    _initial_refresh = false;
  }
  return st;
}
#endif

uint32_t GxEPD2_SSD16XX_Driver::partialChanges() const {
  return (_device != nullptr) ? _device->partialChanges() : 0u;
}

uint16_t GxEPD2_SSD16XX_Driver::canvasWidth() const {
  return (_device != nullptr) ? _device->width() : 0u;
}

uint16_t GxEPD2_SSD16XX_Driver::canvasHeight() const {
  return (_device != nullptr) ? _device->height() : 0u;
}

#if !GXEPD2_SSD16XX_1BPP
uint16_t GxEPD2_SSD16XX_Driver::canvasStrideLevel() const {
  return (_device != nullptr) ? _device->strideLevel() : 0u;
}

size_t GxEPD2_SSD16XX_Driver::canvasBytes() const {
  return (_device != nullptr) ? _device->levelSize() : 0u;
}
#endif

bool GxEPD2_SSD16XX_Driver::isReady() const {
  return (_device != nullptr) && _device->ready();
}

const char* GxEPD2_SSD16XX_Driver::panelName() const {
  if (_device == nullptr || _device->panel() == nullptr) return "";
  return _device->panel()->name;
}

void GxEPD2_SSD16XX_Driver::probeReset() {
  if (_device != nullptr) _device->probeReset();
}

void GxEPD2_SSD16XX_Driver::probeDump() {
  if (_device != nullptr) _device->probeDump();
}
