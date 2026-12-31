// Refresh modes and per-pixel state machine (pure computation, no I/O).

#ifndef _GXEPD2_SSD16XX_REFRESH_H_
#define _GXEPD2_SSD16XX_REFRESH_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_canvas.h"
#include "ssd16xx_config.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

#if !GXEPD2_SSD16XX_1BPP
enum class DriveState : uint8_t {
  Idle = 0,
  Active,
  ActiveMaint,
  MaintPending,
  HoldPending,
};

struct PixelState {
  uint8_t level;
  uint8_t flags;
};

class RefreshEngine {
 public:
  RefreshEngine(const PanelDesc& panel, Canvas& canvas);
  ~RefreshEngine();

  Status allocate();
  void resetState();

  // Produce the two RAM planes for one scan; returns false if no frame is due.
  bool preDisplay(RefreshMode mode, const uint8_t** bw, const uint8_t** red);
  // Commit the scan result to the pixel state machine.
  void postDisplay(RefreshMode mode);

  bool morePending() const { return _drive_state != DriveState::Idle; }
  uint32_t partialChanges() const { return _partial_changes; }
  size_t fbSize() const { return _fb_size; }
  uint16_t strideLevel() const { return _stride_level; }

 private:
  void deallocate();
  bool fullPre(const uint8_t** bw, const uint8_t** red);
  void fullPost();
  bool partialPre(const uint8_t** bw, const uint8_t** red);
  void partialPost();
  bool partialOtpPre(const uint8_t** bw, const uint8_t** red);
  void partialOtpPost();
  void syncBinaryState();
  void levelToBin(uint8_t* bin) const;
  void partialChangesAdd(uint32_t frame_changed);
  unsigned doseBudget(unsigned level, unsigned tgt) const;
  bool partialMarkWhite();
  void partialDiff2bppByte(unsigned bx, uint8_t diff, uint8_t val, PixelState* p, uint8_t* mb,
                           uint8_t* mw, uint8_t* sw, bool* active, uint32_t* frame_changed);
  void partialPostMaskByte(unsigned i, PixelState* p, uint8_t* mb, uint8_t* mw, uint8_t* sw,
                           bool* any_remaining);

  const PanelDesc& _panel;
  Canvas& _canvas;
  uint16_t _stride;
  uint16_t _stride_level;
  size_t _fb_size;
  size_t _level_size;

  uint8_t* _pool;
  uint8_t* _target_cache;
  uint8_t* _mask_white;
  uint8_t* _mask_black;
  uint8_t* _settled_white;
  PixelState* _pixel;

  DriveState _drive_state;
  uint8_t _maint_ticks;
  uint32_t _partial_changes;
};
#endif  // !GXEPD2_SSD16XX_1BPP

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_REFRESH_H_
