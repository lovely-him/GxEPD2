#include "ssd16xx_mono_canvas.h"

#if GXEPD2_SSD16XX_1BPP
#include <stdlib.h>
#include <string.h>

namespace gxepd2_ssd16xx {

MonoCanvas::MonoCanvas()
    : _framebuffer(nullptr),
      _width(0),
      _height(0),
      _stride(0),
      _fb_size(0),
      _dirty(false) {}

MonoCanvas::~MonoCanvas() { deallocate(); }

uint8_t MonoCanvas::tailMask(uint16_t width) {
  const unsigned rem = width & 7u;
  return rem != 0u ? (uint8_t)(0xFFu << (8u - rem)) : 0xFFu;
}

void MonoCanvas::fillBuffer(bool white) {
  if (_framebuffer == nullptr || _stride == 0) return;
  if (white) {
    const uint8_t tail = tailMask(_width);
    for (uint16_t y = 0; y < _height; y++) {
      uint8_t* row = _framebuffer + (size_t)y * _stride;
      memset(row, 0xFF, _stride);
      row[_stride - 1u] &= tail;
    }
  } else {
    memset(_framebuffer, 0, _fb_size);
  }
}

void MonoCanvas::deallocate() {
  if (_framebuffer != nullptr) {
    free(_framebuffer);
    _framebuffer = nullptr;
  }
  _width = 0;
  _height = 0;
  _stride = 0;
  _fb_size = 0;
  _dirty = false;
}

Status MonoCanvas::allocate(uint16_t width, uint16_t height) {
  if (width == 0u || height == 0u) {
    deallocate();
    return Status::InvalidArg;
  }
  if (_framebuffer != nullptr && _width == width && _height == height) {
    fillBuffer(true);
    _dirty = false;
    return Status::Ok;
  }

  deallocate();
  _width = width;
  _height = height;
  _stride = (uint16_t)((width + 7u) / 8u);
  _fb_size = (size_t)_stride * (size_t)height;
  _framebuffer = (uint8_t*)malloc(_fb_size);
  if (_framebuffer == nullptr) {
    deallocate();
    return Status::NoMem;
  }
  fillBuffer(true);
  _dirty = false;
  return Status::Ok;
}

Status MonoCanvas::fillLevel(uint8_t level) {
  if (_framebuffer == nullptr) return Status::InvalidArg;
  if (level != LEVEL_K && level != LEVEL_W) return Status::InvalidArg;
  fillBuffer(level == LEVEL_W);
  _dirty = true;
  return Status::Ok;
}

}  // namespace gxepd2_ssd16xx
#endif  // GXEPD2_SSD16XX_1BPP
