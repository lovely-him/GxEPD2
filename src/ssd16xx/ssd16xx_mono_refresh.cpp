#include "ssd16xx_mono_refresh.h"

#if GXEPD2_SSD16XX_1BPP
#include <stdlib.h>
#include <string.h>

namespace gxepd2_ssd16xx {

static uint8_t monoTailMask(uint16_t width) {
  const unsigned rem = width & 7u;
  return rem != 0u ? (uint8_t)(0xFFu << (8u - rem)) : 0xFFu;
}

MonoRefreshEngine::MonoRefreshEngine(const PanelDesc& panel, MonoCanvas& canvas)
    : _panel(panel),
      _canvas(canvas),
      _stride((uint16_t)((panel.width + 7u) / 8u)),
      _fb_size((size_t)_stride * (size_t)panel.height),
      _pool(nullptr),
      _target(nullptr),
      _mask_white(nullptr),
      _mask_black(nullptr),
      _settled_white(nullptr),
      _count(nullptr),
      _drive_state(DriveState::Idle),
      _maint_ticks(0),
      _partial_changes(0) {}

MonoRefreshEngine::~MonoRefreshEngine() { deallocate(); }

void MonoRefreshEngine::deallocate() {
  if (_pool != nullptr) {
    free(_pool);
    _pool = nullptr;
  }
  _target = nullptr;
  _mask_white = nullptr;
  _mask_black = nullptr;
  _settled_white = nullptr;
  _count = nullptr;
}

Status MonoRefreshEngine::allocate() {
  const uint16_t stride = (uint16_t)((_panel.width + 7u) / 8u);
  const size_t fb_size = (size_t)stride * (size_t)_panel.height;
  if (fb_size == 0u) return Status::InvalidArg;
  if (_pool != nullptr && (_stride != stride || _fb_size != fb_size)) {
    deallocate();
  }
  _stride = stride;
  _fb_size = fb_size;

  if (_pool == nullptr) {
    _pool = (uint8_t*)malloc(_fb_size * 8u);
    if (_pool == nullptr) {
      deallocate();
      return Status::NoMem;
    }
  }

  _target = _pool;
  _mask_white = _target + _fb_size;
  _mask_black = _mask_white + _fb_size;
  _settled_white = _mask_black + _fb_size;
  _count = _settled_white + _fb_size;

  resetState();
  return Status::Ok;
}

void MonoRefreshEngine::resetState() {
  if (_pool == nullptr) return;

  (void)_canvas.fillLevel(LEVEL_W);
  _canvas.clearDirty();

  const uint8_t tail = monoTailMask(_panel.width);
  for (uint16_t y = 0; y < _panel.height; y++) {
    uint8_t* row = _target + (size_t)y * _stride;
    memset(row, 0xFF, _stride);
    row[_stride - 1u] &= tail;
  }
  memcpy(_settled_white, _target, _fb_size);
  memset(_mask_white, 0, _fb_size);
  memset(_mask_black, 0, _fb_size);
  memset(_count, 0, _fb_size * 4u);

  _drive_state = DriveState::Idle;
  _maint_ticks = 0;
  _partial_changes = 0;
}

void MonoRefreshEngine::partialChangesAdd(uint32_t frame_changed) {
  if (frame_changed == 0u) return;
  if (UINT32_MAX - _partial_changes < frame_changed) {
    _partial_changes = UINT32_MAX;
  } else {
    _partial_changes += frame_changed;
  }
}

bool MonoRefreshEngine::preDisplay(RefreshMode mode, const uint8_t** bw, const uint8_t** red) {
  switch (mode) {
    case RefreshMode::Full:
    case RefreshMode::FullOtp:
      return fullPre(bw, red);
    case RefreshMode::Partial:
      return partialPre(bw, red);
    case RefreshMode::PartialOtp:
      return partialOtpPre(bw, red);
    default:
      return false;
  }
}

void MonoRefreshEngine::postDisplay(RefreshMode mode) {
  switch (mode) {
    case RefreshMode::Full:
    case RefreshMode::FullOtp:
      fullPost();
      break;
    case RefreshMode::Partial:
      partialPost();
      break;
    case RefreshMode::PartialOtp:
      partialOtpPost();
      break;
    default:
      break;
  }
}

// ---- FULL / FULL_OTP ------------------------------------------------------

bool MonoRefreshEngine::fullPre(const uint8_t** bw, const uint8_t** red) {
  if (_pool == nullptr) return false;
  memcpy(_mask_white, _canvas.data(), _fb_size);
  _canvas.clearDirty();
  *bw = _mask_white;
  *red = _mask_white;
  return true;
}

void MonoRefreshEngine::fullPost() {
  if (_pool == nullptr) return;
  syncBinaryState();
  _partial_changes = 0;
}

// ---- PARTIAL (custom 1bpp fast refresh) -----------------------------------

bool MonoRefreshEngine::partialPre(const uint8_t** bw, const uint8_t** red) {
  if (_pool == nullptr) return false;

  bool active = (_drive_state == DriveState::Active ||
                 _drive_state == DriveState::ActiveMaint);
  const uint8_t budget_white = (uint8_t)_panel.dose[LEVEL_K][LEVEL_W];
  const uint8_t budget_black = (uint8_t)_panel.dose[LEVEL_W][LEVEL_K];

  if (_canvas.dirty()) {
    _canvas.clearDirty();
    const uint8_t* canvas = _canvas.data();
    uint8_t* c0 = _count;
    uint8_t* c1 = c0 + _fb_size;
    uint8_t* c2 = c1 + _fb_size;
    uint8_t* c3 = c2 + _fb_size;
    uint32_t frame_changed = 0;

    for (size_t i = 0; i < _fb_size; i++) {
      const uint8_t diff = (uint8_t)(canvas[i] ^ _target[i]);
      if (diff == 0u) continue;
      frame_changed += (uint32_t)__builtin_popcount((unsigned)diff);
      for (unsigned k = 0; k < 8u; k++) {
        const uint8_t bit = (uint8_t)(0x80u >> k);
        if ((diff & bit) == 0u) continue;
        const bool white = (canvas[i] & bit) != 0u;
        const uint8_t budget = white ? budget_white : budget_black;
        if ((budget & 0x01u) != 0u) c0[i] |= bit; else c0[i] &= (uint8_t)~bit;
        if ((budget & 0x02u) != 0u) c1[i] |= bit; else c1[i] &= (uint8_t)~bit;
        if ((budget & 0x04u) != 0u) c2[i] |= bit; else c2[i] &= (uint8_t)~bit;
        if ((budget & 0x08u) != 0u) c3[i] |= bit; else c3[i] &= (uint8_t)~bit;
        if (white) _target[i] |= bit; else _target[i] &= (uint8_t)~bit;
        _settled_white[i] &= (uint8_t)~bit;
        active = true;
      }
    }
    partialChangesAdd(frame_changed);
  }

  const uint8_t* c0 = _count;
  const uint8_t* c1 = c0 + _fb_size;
  const uint8_t* c2 = c1 + _fb_size;
  const uint8_t* c3 = c2 + _fb_size;
  for (size_t i = 0; i < _fb_size; i++) {
    const uint8_t active_bits = (uint8_t)(c0[i] | c1[i] | c2[i] | c3[i]);
    _mask_white[i] = (uint8_t)(active_bits & _target[i]);
    _mask_black[i] = (uint8_t)(active_bits & (uint8_t)~_target[i]);
  }

  bool has_frame = false;
  if (active) {
    if (_maint_ticks >= (uint8_t)GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD) {
      for (size_t i = 0; i < _fb_size; i++) {
        const uint8_t w = _settled_white[i];
        if (w != 0u) _mask_white[i] |= w;
      }
      _maint_ticks = 0u;
      _drive_state = DriveState::ActiveMaint;
    } else {
      _drive_state = DriveState::Active;
    }
    has_frame = true;
  } else if (_drive_state == DriveState::MaintPending) {
    bool any = false;
    for (size_t i = 0; i < _fb_size; i++) {
      const uint8_t w = _settled_white[i];
      if (w != 0u) {
        _mask_white[i] |= w;
        any = true;
      }
    }
    if (any) {
      _maint_ticks = 0u;
    } else {
      _drive_state = DriveState::Idle;
    }
    has_frame = true;
  } else if (_drive_state == DriveState::HoldPending) {
    _drive_state = DriveState::Idle;
    has_frame = true;
  }

  if (has_frame) {
    *bw = _mask_white;
    *red = _mask_black;
  }
  return has_frame;
}

void MonoRefreshEngine::partialPost() {
  const DriveState state = _drive_state;
  const bool active_frame = (state == DriveState::Active ||
                             state == DriveState::ActiveMaint);
  const bool maint_merged = (state == DriveState::ActiveMaint);

  if (state == DriveState::MaintPending) {
    memset(_mask_white, 0, _fb_size);
    _drive_state = DriveState::HoldPending;
    return;
  }
  if (!active_frame) return;

  uint8_t* c0 = _count;
  uint8_t* c1 = c0 + _fb_size;
  uint8_t* c2 = c1 + _fb_size;
  uint8_t* c3 = c2 + _fb_size;
  bool any_remaining = false;

  for (size_t i = 0; i < _fb_size; i++) {
    const uint8_t old0 = c0[i];
    const uint8_t old1 = c1[i];
    const uint8_t old2 = c2[i];
    const uint8_t old3 = c3[i];
    const uint8_t old_active = (uint8_t)(old0 | old1 | old2 | old3);
    if (old_active == 0u) continue;

    // Bit-sliced decrement of every active 4-bit counter.
    uint8_t borrow = old_active;
    const uint8_t new0 = (uint8_t)(old0 ^ borrow);
    borrow &= (uint8_t)~old0;
    const uint8_t new1 = (uint8_t)(old1 ^ borrow);
    borrow &= (uint8_t)~old1;
    const uint8_t new2 = (uint8_t)(old2 ^ borrow);
    borrow &= (uint8_t)~old2;
    const uint8_t new3 = (uint8_t)(old3 ^ borrow);

    const uint8_t new_active = (uint8_t)(new0 | new1 | new2 | new3);
    const uint8_t now_zero = (uint8_t)(old_active & (uint8_t)~new_active);
    c0[i] = new0;
    c1[i] = new1;
    c2[i] = new2;
    c3[i] = new3;

    _settled_white[i] = (uint8_t)((_settled_white[i] & (uint8_t)~old_active) |
                                  (now_zero & _target[i]));
    if (new_active != 0u) any_remaining = true;
  }

  if (_maint_ticks < (uint8_t)GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD) {
    _maint_ticks++;
  }
  if (any_remaining) {
    _drive_state = DriveState::Active;
  } else if (maint_merged) {
    _drive_state = DriveState::HoldPending;
  } else {
    _drive_state = DriveState::MaintPending;
  }
}

// ---- PARTIAL_OTP ----------------------------------------------------------

bool MonoRefreshEngine::partialOtpPre(const uint8_t** bw, const uint8_t** red) {
  if (_pool == nullptr) return false;
  memcpy(_mask_white, _canvas.data(), _fb_size);
  memcpy(_mask_black, _target, _fb_size);
  _canvas.clearDirty();
  _drive_state = DriveState::Idle;

  uint32_t frame_changed = 0;
  for (size_t i = 0; i < _fb_size; i++) {
    frame_changed +=
        (uint32_t)__builtin_popcount((unsigned)(_mask_white[i] ^ _mask_black[i]));
  }
  partialChangesAdd(frame_changed);
  *bw = _mask_white;
  *red = _mask_black;
  return true;
}

void MonoRefreshEngine::partialOtpPost() { syncBinaryState(); }

// ---- Shared state helpers -------------------------------------------------

void MonoRefreshEngine::syncBinaryState() {
  if (_pool == nullptr) return;
  memcpy(_target, _mask_white, _fb_size);
  memset(_count, 0, _fb_size * 4u);
  memcpy(_settled_white, _target, _fb_size);
  memset(_mask_white, 0, _fb_size);
  memset(_mask_black, 0, _fb_size);
  _drive_state = DriveState::Idle;
  _maint_ticks = 0;
}

}  // namespace gxepd2_ssd16xx
#endif  // GXEPD2_SSD16XX_1BPP
