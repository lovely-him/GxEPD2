// 2bpp K/D/L/W target canvas.
//
// Storage is row-major with strideLevel() = (width + 3) / 4 bytes per row and
// four pixels per byte: pixel 0 uses bits 7:6, pixel 1 bits 5:4, pixel 2 bits
// 3:2 and pixel 3 bits 1:0. Level values are 0=K, 1=D, 2=L, 3=W.

#ifndef _GXEPD2_SSD16XX_CANVAS_H_
#define _GXEPD2_SSD16XX_CANVAS_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

#if !GXEPD2_SSD16XX_1BPP
class Canvas {
 public:
  Canvas();
  ~Canvas();

  // Allocate (or reallocate) storage for width x height pixels. A fresh or
  // resized canvas starts filled with white (level 3) and not dirty.
  Status allocate(uint16_t width, uint16_t height);
  void deallocate();

  Status fillLevel(uint8_t level);
  // Replace the complete canvas; len must equal levelSize().
  Status writeLevelBitmap(const uint8_t* buf, size_t len);

  uint8_t* data() { return _framebuffer; }
  const uint8_t* data() const { return _framebuffer; }
  uint16_t width() const { return _width; }
  uint16_t height() const { return _height; }
  uint16_t stride() const { return _stride; }
  uint16_t strideLevel() const { return _stride_level; }
  size_t fbSize() const { return _fb_size; }
  size_t levelSize() const { return _level_size; }

  bool dirty() const { return _dirty; }
  void markDirty() { _dirty = true; }
  void clearDirty() { _dirty = false; }

 private:
  uint8_t* _framebuffer;
  uint16_t _width;
  uint16_t _height;
  uint16_t _stride;
  uint16_t _stride_level;
  size_t _fb_size;
  size_t _level_size;
  bool _dirty;
};
#endif  // !GXEPD2_SSD16XX_1BPP

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_CANVAS_H_
