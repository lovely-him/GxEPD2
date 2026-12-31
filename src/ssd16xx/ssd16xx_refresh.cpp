#include "ssd16xx_refresh.h"

#if !GXEPD2_SSD16XX_1BPP
#include <stdlib.h>
#include <string.h>

namespace gxepd2_ssd16xx {

static inline unsigned stateTarget(uint8_t flags) { return (unsigned)(flags >> 6); }
static inline unsigned stateRem(uint8_t flags) { return (unsigned)(flags & 0x3Fu); }
static inline uint8_t stateFlags(unsigned target, unsigned rem) {
  return (uint8_t)(((target & 0x03u) << 6) | (rem & 0x3Fu));
}
static inline unsigned levelNibble(uint8_t b) {
  return ((unsigned)(b & 0x80u) >> 4) | ((unsigned)(b & 0x20u) >> 3) |
         ((unsigned)(b & 0x08u) >> 2) | ((unsigned)(b & 0x02u) >> 1);
}

RefreshEngine::RefreshEngine(const PanelDesc& panel, Canvas& canvas)
    : _panel(panel),
      _canvas(canvas),
      _stride((uint16_t)((panel.width + 7u) / 8u)),
      _stride_level((uint16_t)((panel.width + 3u) / 4u)),
      _fb_size((size_t)_stride * (size_t)panel.height),
      _level_size((size_t)_stride_level * (size_t)panel.height),
      _pool(nullptr),
      _target_cache(nullptr),
      _mask_white(nullptr),
      _mask_black(nullptr),
      _settled_white(nullptr),
      _pixel(nullptr),
      _drive_state(DriveState::Idle),
      _maint_ticks(0),
      _partial_changes(0) {}

RefreshEngine::~RefreshEngine() { deallocate(); }

void RefreshEngine::deallocate() {
  if (_pool != nullptr) {
    free(_pool);
    _pool = nullptr;
  }
  if (_pixel != nullptr) {
    free(_pixel);
    _pixel = nullptr;
  }
  _target_cache = nullptr;
  _mask_white = nullptr;
  _mask_black = nullptr;
  _settled_white = nullptr;
}

Status RefreshEngine::allocate() {
  const uint16_t stride = (uint16_t)((_panel.width + 7u) / 8u);
  const uint16_t stride_level = (uint16_t)((_panel.width + 3u) / 4u);
  if (_pool != nullptr && (_stride != stride || _stride_level != stride_level)) {
    deallocate();
  }
  _stride = stride;
  _stride_level = stride_level;
  _fb_size = (size_t)_stride * (size_t)_panel.height;
  _level_size = (size_t)_stride_level * (size_t)_panel.height;

  if (_pool == nullptr) {
    const size_t pool_bytes = _level_size + _fb_size * 3u;
    _pool = (uint8_t*)malloc(pool_bytes);
    if (_pool == nullptr) return Status::NoMem;
  }
  if (_pixel == nullptr) {
    const size_t pixels = (size_t)_panel.width * (size_t)_panel.height;
    _pixel = (PixelState*)calloc(pixels, sizeof(PixelState));
    if (_pixel == nullptr) {
      deallocate();
      return Status::NoMem;
    }
  }

  _target_cache = _pool;
  _mask_white = _target_cache + _level_size;
  _mask_black = _mask_white + _fb_size;
  _settled_white = _mask_black + _fb_size;

  resetState();
  return Status::Ok;
}

void RefreshEngine::resetState() {
  if (_pool == nullptr || _pixel == nullptr) return;

  _canvas.fillLevel(LEVEL_W);
  _canvas.clearDirty();

  memset(_target_cache, 0, _level_size);
  memset(_mask_white, 0, _fb_size);
  memset(_mask_black, 0, _fb_size);
  memset(_settled_white, 0, _fb_size);

  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride_level = _stride_level;
  const unsigned stride = _stride;

  for (unsigned y = 0; y < height; y++) {
    uint8_t* seen = _target_cache + (size_t)y * stride_level;
    uint8_t* sw = _settled_white + (size_t)y * stride;
    PixelState* p = _pixel + (size_t)y * width;
    for (unsigned x = 0; x < width; x++) {
      const uint8_t bit = (uint8_t)(0x80u >> (x & 7u));
      seen[x >> 2] |= (uint8_t)(3u << (6u - 2u * (x & 3u)));
      sw[x >> 3] |= bit;
      p[x].level = (uint8_t)(LEVEL_W * LEVEL_STEP);
      p[x].flags = stateFlags(LEVEL_W, 0);
    }
  }

  _drive_state = DriveState::Idle;
  _maint_ticks = 0;
  _partial_changes = 0;
}

bool RefreshEngine::preDisplay(RefreshMode mode, const uint8_t** bw, const uint8_t** red) {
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

void RefreshEngine::postDisplay(RefreshMode mode) {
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

bool RefreshEngine::fullPre(const uint8_t** bw, const uint8_t** red) {
  levelToBin(_mask_white);
  _canvas.clearDirty();
  *bw = _mask_white;
  *red = _mask_white;
  return true;
}

void RefreshEngine::fullPost() {
  syncBinaryState();
  _partial_changes = 0;
}

// ---- PARTIAL (custom 4-level) ---------------------------------------------

void RefreshEngine::partialChangesAdd(uint32_t frame_changed) {
  if (frame_changed == 0u) return;
  if (UINT32_MAX - _partial_changes < frame_changed) {
    _partial_changes = UINT32_MAX;
  } else {
    _partial_changes += frame_changed;
  }
}

unsigned RefreshEngine::doseBudget(unsigned level, unsigned tgt) const {
  const unsigned low = level / LEVEL_STEP;
  const unsigned frac = level % LEVEL_STEP;
  const unsigned high = low < LEVEL_COUNT - 1u ? low + 1u : low;
  const unsigned scaled = _panel.dose[low][tgt] * (LEVEL_STEP - frac) +
                          _panel.dose[high][tgt] * frac;
  return (scaled + LEVEL_STEP - 1u) / LEVEL_STEP;
}

bool RefreshEngine::partialMarkWhite() {
  bool any = false;
  for (size_t i = 0; i < _fb_size; i++) {
    const uint8_t w = _settled_white[i];
    if (w != 0u) {
      _mask_white[i] |= w;
      any = true;
    }
  }
  return any;
}

void RefreshEngine::partialDiff2bppByte(unsigned bx, uint8_t diff, uint8_t val, PixelState* p,
                                         uint8_t* mb, uint8_t* mw, uint8_t* sw, bool* active,
                                         uint32_t* frame_changed) {
  const unsigned width = _panel.width;
  for (unsigned k = 0; k < 4u; k++) {
    const unsigned shift = 6u - 2u * k;
    if (((diff >> shift) & 3u) == 0u) continue;
    const unsigned x = bx * 4u + k;
    if (x >= width) continue;
    PixelState* s = &p[x];
    const unsigned tgt = (unsigned)((val >> shift) & 3u);
    const int goal = (int)tgt * (int)LEVEL_STEP;
    const unsigned rem = goal != (int)s->level ? doseBudget(s->level, tgt) : 0u;
    s->flags = stateFlags(tgt, rem);

    const uint8_t bit = (uint8_t)(0x80u >> (x & 7u));
    mb[x >> 3] &= (uint8_t)~bit;
    mw[x >> 3] &= (uint8_t)~bit;
    sw[x >> 3] &= (uint8_t)~bit;
    if ((int)s->level != goal) {
      if (goal > (int)s->level) {
        mw[x >> 3] |= bit;
      } else {
        mb[x >> 3] |= bit;
      }
      *active = true;
    } else if (tgt == LEVEL_W) {
      sw[x >> 3] |= bit;
    }
    (*frame_changed)++;
  }
}

bool RefreshEngine::partialPre(const uint8_t** bw, const uint8_t** red) {
  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride = _stride;
  const unsigned stride_level = _stride_level;
  bool active = (_drive_state == DriveState::Active || _drive_state == DriveState::ActiveMaint);

  if (_canvas.dirty()) {
    _canvas.clearDirty();
    uint32_t frame_changed = 0;
    const uint8_t* framebuffer = _canvas.data();

    for (unsigned y = 0; y < height; y++) {
      const uint8_t* row = framebuffer + (size_t)y * stride_level;
      uint8_t* seen = _target_cache + (size_t)y * stride_level;
      PixelState* p = _pixel + (size_t)y * width;
      uint8_t* mb = _mask_black + (size_t)y * stride;
      uint8_t* mw = _mask_white + (size_t)y * stride;
      uint8_t* sw = _settled_white + (size_t)y * stride;

      unsigned bx = 0;
      while (bx + 4u <= stride_level) {
        const uint8_t d0 = (uint8_t)(row[bx] ^ seen[bx]);
        const uint8_t d1 = (uint8_t)(row[bx + 1u] ^ seen[bx + 1u]);
        const uint8_t d2 = (uint8_t)(row[bx + 2u] ^ seen[bx + 2u]);
        const uint8_t d3 = (uint8_t)(row[bx + 3u] ^ seen[bx + 3u]);
        if ((d0 | d1 | d2 | d3) != 0u) {
          if (d0 != 0u) {
            seen[bx] = row[bx];
            partialDiff2bppByte(bx, d0, row[bx], p, mb, mw, sw, &active, &frame_changed);
          }
          if (d1 != 0u) {
            seen[bx + 1u] = row[bx + 1u];
            partialDiff2bppByte(bx + 1u, d1, row[bx + 1u], p, mb, mw, sw, &active,
                                &frame_changed);
          }
          if (d2 != 0u) {
            seen[bx + 2u] = row[bx + 2u];
            partialDiff2bppByte(bx + 2u, d2, row[bx + 2u], p, mb, mw, sw, &active,
                                &frame_changed);
          }
          if (d3 != 0u) {
            seen[bx + 3u] = row[bx + 3u];
            partialDiff2bppByte(bx + 3u, d3, row[bx + 3u], p, mb, mw, sw, &active,
                                &frame_changed);
          }
        }
        bx += 4u;
      }
      for (; bx < stride_level; bx++) {
        const uint8_t diff = (uint8_t)(row[bx] ^ seen[bx]);
        if (diff != 0u) {
          seen[bx] = row[bx];
          partialDiff2bppByte(bx, diff, row[bx], p, mb, mw, sw, &active, &frame_changed);
        }
      }
    }
    partialChangesAdd(frame_changed);
  }

  bool has_frame = false;
  if (active) {
    if (_maint_ticks >= (uint8_t)GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD) {
      (void)partialMarkWhite();
      _maint_ticks = 0u;
      _drive_state = DriveState::ActiveMaint;
    } else {
      _drive_state = DriveState::Active;
    }
    has_frame = true;
  } else if (_drive_state == DriveState::MaintPending) {
    if (partialMarkWhite()) {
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

void RefreshEngine::partialPostMaskByte(unsigned i, PixelState* p, uint8_t* mb, uint8_t* mw,
                                        uint8_t* sw, bool* any_remaining) {
  unsigned bits = mb[i] | mw[i];
  while (bits != 0u) {
    const unsigned k = (unsigned)__builtin_ctz(bits);
    bits &= bits - 1u;
    const unsigned x = i * 8u + 7u - k;
    PixelState* s = &p[x];
    const unsigned tgt = stateTarget(s->flags);
    const int goal = (int)tgt * (int)LEVEL_STEP;
    const uint8_t clear = (uint8_t)~(1u << k);

    if ((int)s->level == goal) {
      mw[i] &= clear;
      continue;
    }
    const unsigned rem = stateRem(s->flags);
    if (rem <= 1) {
      s->level = (uint8_t)goal;
      s->flags = stateFlags(tgt, 0);
      mb[i] &= clear;
      mw[i] &= clear;
      if (tgt == LEVEL_W) {
        sw[i] |= (uint8_t)(1u << k);
      } else {
        sw[i] &= clear;
      }
    } else {
      s->level = (uint8_t)((int)s->level + (goal - (int)s->level) / (int)rem);
      s->flags = stateFlags(tgt, rem - 1u);
      sw[i] &= clear;
      *any_remaining = true;
    }
  }
}

void RefreshEngine::partialPost() {
  const DriveState state = _drive_state;
  const bool active_frame = (state == DriveState::Active || state == DriveState::ActiveMaint);
  const bool maint_merged = (state == DriveState::ActiveMaint);
  bool any_remaining = false;

  if (state == DriveState::MaintPending) {
    memset(_mask_white, 0, _fb_size);
    _drive_state = DriveState::HoldPending;
    return;
  }

  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride = _stride;

  for (unsigned y = 0; y < height; y++) {
    PixelState* p = _pixel + (size_t)y * width;
    uint8_t* mb = _mask_black + (size_t)y * stride;
    uint8_t* mw = _mask_white + (size_t)y * stride;
    uint8_t* sw = _settled_white + (size_t)y * stride;

    if (maint_merged) {
      for (unsigned i = 0; i < stride; i++) {
        mw[i] &= (uint8_t)~sw[i];
      }
    }
    unsigned i = 0;
    while (i + 4u <= stride) {
      const unsigned v = (unsigned)mb[i] | mw[i] | mb[i + 1u] | mw[i + 1u] |
                         mb[i + 2u] | mw[i + 2u] | mb[i + 3u] | mw[i + 3u];
      if (v != 0u) {
        for (unsigned j = 0; j < 4u; j++) {
          if ((mb[i + j] | mw[i + j]) != 0u) {
            partialPostMaskByte(i + j, p, mb, mw, sw, &any_remaining);
          }
        }
      }
      i += 4u;
    }
    for (; i < stride; i++) {
      if ((mb[i] | mw[i]) != 0u) {
        partialPostMaskByte(i, p, mb, mw, sw, &any_remaining);
      }
    }
  }

  if (active_frame) {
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
}

// ---- PARTIAL_OTP ----------------------------------------------------------

bool RefreshEngine::partialOtpPre(const uint8_t** bw, const uint8_t** red) {
  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride = _stride;

  levelToBin(_mask_white);
  _canvas.clearDirty();
  memset(_mask_black, 0, _fb_size);
  _drive_state = DriveState::Idle;

  for (unsigned y = 0; y < height; y++) {
    const PixelState* p = _pixel + (size_t)y * width;
    uint8_t* old_row = _mask_black + (size_t)y * stride;
    for (unsigned x = 0; x < width; x++) {
      if (p[x].level >= (uint8_t)(LEVEL_L * LEVEL_STEP)) {
        old_row[x >> 3] |= (uint8_t)(0x80u >> (x & 7u));
      }
    }
  }

  uint32_t frame_changed = 0;
  for (size_t i = 0; i < _fb_size; i++) {
    frame_changed +=
        (uint32_t)__builtin_popcount((unsigned)(_mask_black[i] ^ _mask_white[i]));
  }
  partialChangesAdd(frame_changed);
  *bw = _mask_white;
  *red = _mask_black;
  return true;
}

void RefreshEngine::partialOtpPost() { syncBinaryState(); }

// ---- Shared state helpers -------------------------------------------------

void RefreshEngine::levelToBin(uint8_t* bin) const {
  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride_level = _stride_level;
  const unsigned stride = _stride;
  const uint8_t* framebuffer = _canvas.data();

  for (unsigned y = 0; y < height; y++) {
    const uint8_t* src = framebuffer + (size_t)y * stride_level;
    uint8_t* dst = bin + (size_t)y * stride;
    for (unsigned i = 0; i < stride_level; i += 2u) {
      const unsigned hi = levelNibble(src[i]);
      const unsigned lo = (i + 1u < stride_level) ? levelNibble(src[i + 1u]) : 0u;
      dst[i >> 1] = (uint8_t)((hi << 4) | lo);
    }
  }
  if ((width & 7u) != 0u) {
    const uint8_t tail = (uint8_t)(0xFFu << (8u - (width & 7u)));
    for (size_t i = stride - 1u; i < _fb_size; i += stride) {
      bin[i] &= tail;
    }
  }
}

void RefreshEngine::syncBinaryState() {
  const unsigned width = _panel.width;
  const unsigned height = _panel.height;
  const unsigned stride_level = _stride_level;
  const unsigned stride = _stride;

  for (unsigned y = 0; y < height; y++) {
    const uint8_t* plane = _mask_white + (size_t)y * stride;
    PixelState* p = _pixel + (size_t)y * width;
    uint8_t* seen = _target_cache + (size_t)y * stride_level;
    uint8_t* sw = _settled_white + (size_t)y * stride;

    memset(seen, 0, stride_level);
    memset(sw, 0, stride);
    for (unsigned x = 0; x < width; x++) {
      const uint8_t bit = (uint8_t)(0x80u >> (x & 7u));
      const bool white = (plane[x >> 3] & bit) != 0u;
      const unsigned tgt = white ? LEVEL_W : LEVEL_K;
      p[x].level = (uint8_t)(tgt * LEVEL_STEP);
      p[x].flags = stateFlags(tgt, 0);
      if (white) {
        seen[x >> 2] |= (uint8_t)(3u << (6u - 2u * (x & 3u)));
        sw[x >> 3] |= bit;
      }
    }
  }
  memset(_mask_black, 0, _fb_size);
  memset(_mask_white, 0, _fb_size);
  _drive_state = DriveState::Idle;
  _maint_ticks = 0;
}

}  // namespace gxepd2_ssd16xx
#endif  // !GXEPD2_SSD16XX_1BPP
