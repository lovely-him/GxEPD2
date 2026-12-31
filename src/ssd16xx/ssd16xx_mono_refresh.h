// 1bpp monochrome refresh engine for the GXEPD2_SSD16XX_1BPP build.
//
// The engine keeps a committed 1bpp target plane, four bit-sliced counter
// planes (4 bits per pixel, 0..15) and the two panel planes. Custom Partial
// refresh uses InkBoy-style countdowns: changed pixels are loaded with the
// K/W dose budget on preDisplay(), decremented in postDisplay() after the
// refresh command has been accepted, and cleared when the counter reaches 0.
// FullOtp/PartialOtp and custom Full keep their normal plane-based behaviour.
//
// White maintenance (GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD) is retained via a
// 1bpp settled-white mask.

#ifndef _GXEPD2_SSD16XX_MONO_REFRESH_H_
#define _GXEPD2_SSD16XX_MONO_REFRESH_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_mono_canvas.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

#if GXEPD2_SSD16XX_1BPP
class MonoRefreshEngine {
 public:
  MonoRefreshEngine(const PanelDesc& panel, MonoCanvas& canvas);
  ~MonoRefreshEngine();

  // Allocate/reuse target, mask, settled-white and counter buffers.
  Status allocate();
  void deallocate();

  // Reinitialize the engine to a clean white state (counters cleared).
  void resetState();

  // Prepare the planes for one scan. Returns false when no frame is due.
  bool preDisplay(RefreshMode mode, const uint8_t** bw, const uint8_t** red);
  // Commit the issued scan (called immediately after the refresh command was
  // accepted by the controller; BUSY completion does not change this state).
  void postDisplay(RefreshMode mode);

  bool morePending() const { return _drive_state != DriveState::Idle; }
  uint32_t partialChanges() const { return _partial_changes; }
  size_t fbSize() const { return _fb_size; }

 private:
  enum class DriveState : uint8_t {
    Idle = 0,
    Active,
    ActiveMaint,
    MaintPending,
    HoldPending,
  };

  bool fullPre(const uint8_t** bw, const uint8_t** red);
  void fullPost();
  bool partialPre(const uint8_t** bw, const uint8_t** red);
  void partialPost();
  bool partialOtpPre(const uint8_t** bw, const uint8_t** red);
  void partialOtpPost();

  void partialChangesAdd(uint32_t frame_changed);
  void syncBinaryState();

  const PanelDesc& _panel;
  MonoCanvas& _canvas;
  uint16_t _stride;
  size_t _fb_size;

  // One contiguous pool: target, mask_white, mask_black, settled_white and
  // four count bit-planes (each _fb_size bytes).
  uint8_t* _pool;
  uint8_t* _target;
  uint8_t* _mask_white;
  uint8_t* _mask_black;
  uint8_t* _settled_white;
  uint8_t* _count;

  DriveState _drive_state;
  uint8_t _maint_ticks;
  uint32_t _partial_changes;
};
#endif  // GXEPD2_SSD16XX_1BPP

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_MONO_REFRESH_H_
