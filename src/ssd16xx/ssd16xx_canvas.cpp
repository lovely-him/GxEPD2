#include "ssd16xx_canvas.h"

#if !GXEPD2_SSD16XX_1BPP
#include <stdlib.h>
#include <string.h>

namespace gxepd2_ssd16xx {

Canvas::Canvas()
    : _framebuffer(nullptr),
      _width(0),
      _height(0),
      _stride(0),
      _stride_level(0),
      _fb_size(0),
      _level_size(0),
      _dirty(false) {}

Canvas::~Canvas() { deallocate(); }

void Canvas::deallocate() {
  if (_framebuffer != nullptr) {
    free(_framebuffer);
    _framebuffer = nullptr;
  }
  _width = 0;
  _height = 0;
  _stride = 0;
  _stride_level = 0;
  _fb_size = 0;
  _level_size = 0;
  _dirty = false;
}

Status Canvas::allocate(uint16_t width, uint16_t height) {
  if (_framebuffer != nullptr && _width == width && _height == height) {
    memset(_framebuffer, 0xFF, _level_size);
    _dirty = false;
    return Status::Ok;
  }

  deallocate();
  _width = width;
  _height = height;
  _stride = (uint16_t)((width + 7u) / 8u);
  _stride_level = (uint16_t)((width + 3u) / 4u);
  _fb_size = (size_t)_stride * (size_t)height;
  _level_size = (size_t)_stride_level * (size_t)height;

  _framebuffer = (uint8_t*)malloc(_level_size);
  if (_framebuffer == nullptr) {
    deallocate();
    return Status::NoMem;
  }
  memset(_framebuffer, 0xFF, _level_size);
  _dirty = false;
  return Status::Ok;
}

Status Canvas::fillLevel(uint8_t level) {
  if (_framebuffer == nullptr || level > LEVEL_W) return Status::InvalidArg;
  memset(_framebuffer, (uint8_t)(level * 0x55u), _level_size);
  _dirty = true;
  return Status::Ok;
}

Status Canvas::writeLevelBitmap(const uint8_t* buf, size_t len) {
  if (_framebuffer == nullptr || buf == nullptr) return Status::InvalidArg;
  if (len != _level_size) return Status::InvalidSize;
  memcpy(_framebuffer, buf, len);
  _dirty = true;
  return Status::Ok;
}

}  // namespace gxepd2_ssd16xx
#endif  // !GXEPD2_SSD16XX_1BPP
