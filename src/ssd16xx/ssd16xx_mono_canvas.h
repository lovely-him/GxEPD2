// 1bpp K/W target canvas used by the GXEPD2_SSD16XX_1BPP build.
//
// Storage is row-major, MSB first, one bit per pixel: 1 = W (white), 0 = K
// (black). Row stride is (width + 7) / 8 bytes; padding bits past width are 0.

#ifndef _GXEPD2_SSD16XX_MONO_CANVAS_H_
#define _GXEPD2_SSD16XX_MONO_CANVAS_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

#if GXEPD2_SSD16XX_1BPP
class MonoCanvas {
 public:
  MonoCanvas();
  ~MonoCanvas();

  // Allocate (or reuse) storage for width x height pixels. A fresh canvas is
  // filled with white (K/W only) and not dirty.
  Status allocate(uint16_t width, uint16_t height);
  void deallocate();

  // Fill the complete canvas. Only LEVEL_K (0) and LEVEL_W (3) are valid.
  Status fillLevel(uint8_t level);

  uint8_t* data() { return _framebuffer; }
  const uint8_t* data() const { return _framebuffer; }
  uint16_t width() const { return _width; }
  uint16_t height() const { return _height; }
  uint16_t stride() const { return _stride; }
  size_t fbSize() const { return _fb_size; }

  bool dirty() const { return _dirty; }
  void markDirty() { _dirty = true; }
  void clearDirty() { _dirty = false; }

 private:
  void fillBuffer(bool white);
  static uint8_t tailMask(uint16_t width);

  uint8_t* _framebuffer;
  uint16_t _width;
  uint16_t _height;
  uint16_t _stride;
  size_t _fb_size;
  bool _dirty;
};
#endif  // GXEPD2_SSD16XX_1BPP

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_MONO_CANVAS_H_
