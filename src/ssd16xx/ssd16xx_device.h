// SSD16xx device facade: orchestrates canvas, refresh engine, controller and
// probe. The driver adapter owns one Device instance, which holds a reference
// to the static panel descriptor for the lifetime of the device.
//
// A hard refresh fault sets Health::NeedReset. Further refresh operations
// return Status::InvalidState until Device::allocate()/driver init() resets the
// controller mode, canvas and refresh state (contract A).

#ifndef _GXEPD2_SSD16XX_DEVICE_H_
#define _GXEPD2_SSD16XX_DEVICE_H_

#include <Arduino.h>
#include <SPI.h>

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_controller.h"
#include "ssd16xx_io.h"
#include "ssd16xx_probe.h"
#include "ssd16xx_types.h"
#if GXEPD2_SSD16XX_1BPP
#include "ssd16xx_mono_canvas.h"
#include "ssd16xx_mono_refresh.h"
#else
#include "ssd16xx_canvas.h"
#include "ssd16xx_refresh.h"
#endif

namespace gxepd2_ssd16xx {

#if GXEPD2_SSD16XX_1BPP
using Canvas = MonoCanvas;
using RefreshEngine = MonoRefreshEngine;
#endif

class Device {
 public:
  Device(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst, int8_t busy, uint8_t busy_level,
         const PanelDesc& panel);

  // Allocate canvas and refresh state (idempotent for the same panel size).
  Status allocate();
  bool allocated() const { return _allocated; }
  // True only while no refresh fault requires an explicit init()/reset.
  bool ready() const;

#if !GXEPD2_SSD16XX_1BPP
  Status fillLevel(uint8_t level);
  Status writeLevelBitmap(const uint8_t* buf, size_t len);
  uint16_t strideLevel() const { return _canvas.strideLevel(); }
  size_t levelSize() const { return _canvas.levelSize(); }
#endif
  uint8_t* frameBuffer() { return _canvas.data(); }
  void markCanvasDirty() { _canvas.markDirty(); }

  uint16_t width() const { return _canvas.width(); }
  uint16_t height() const { return _canvas.height(); }
  uint16_t stride() const { return _canvas.stride(); }
  size_t fbSize() const { return _canvas.fbSize(); }
  const PanelDesc* panel() const { return &_panel; }

  Status refresh(RefreshMode mode, bool wait, bool* more);
#if !GXEPD2_SSD16XX_1BPP
  Status calibPush(const uint8_t* black_mask, const uint8_t* white_mask);
#endif
  uint32_t partialChanges() const { return _refreshEngine.partialChanges(); }

  Status powerOff();
  Status sleep();

  // Panel-layer synchronization: wait for a previously issued activation
  // refresh to finish if one is still pending. Independent of refresh progress.
  Status wait();

  void probeReset();
  void probeDump();

 private:
  enum class Health : uint8_t { Ok = 0, NeedReset, Dead };
  static const uint8_t MODE_NONE = 0xFF;
  static const uint32_t BUSY_TIMEOUT_MS = 4000u;

  Status panelReady();
  Status waitPending();
  Status panelFail(Status st) {
    _health = Health::NeedReset;
    return st;
  }
  Status ensureMode(RefreshMode mode);
  Status writePlanes(const uint8_t* bw, const uint8_t* red);

  Probe _probe;
  PanelIo _io;
  const PanelDesc& _panel;
  Ssd16xxController _controller;
  Canvas _canvas;
  RefreshEngine _refreshEngine;

  uint8_t _current_mode;
  Health _health;
  // True while a panel activation refresh has been issued but its BUSY
  // completion has not been waited for yet. This is panel-layer wait debt,
  // never part of refresh-engine progress (more).
  bool _refresh_pending;
  bool _allocated;
};

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_DEVICE_H_
