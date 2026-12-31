#include "ssd16xx_device.h"

namespace gxepd2_ssd16xx {

Device::Device(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst, int8_t busy, uint8_t busy_level,
               const PanelDesc& panel)
    : _probe(),
      _io(spi, cs, dc, rst, busy, busy_level, _probe),
      _panel(panel),
      _controller(_io, panel, _probe),
      _canvas(),
      _refreshEngine(panel, _canvas),
      _current_mode(MODE_NONE),
      _health(Health::Ok),
      _refresh_pending(false),
      _allocated(false) {}

Status Device::allocate() {
  Status st = _canvas.allocate(_panel.width, _panel.height);
  if (st != Status::Ok) {
    _allocated = false;
    return st;
  }
  st = _refreshEngine.allocate();
  if (st != Status::Ok) {
    _allocated = false;
    return st;
  }
  _io.begin();
  _current_mode = MODE_NONE;
  _health = Health::Ok;
  _refresh_pending = false;
  _allocated = true;
  return Status::Ok;
}

bool Device::ready() const { return _allocated && _health == Health::Ok; }

#if !GXEPD2_SSD16XX_1BPP
Status Device::fillLevel(uint8_t level) {
  if (!_allocated) return Status::InvalidState;
  return _canvas.fillLevel(level);
}

Status Device::writeLevelBitmap(const uint8_t* buf, size_t len) {
  if (!_allocated) return Status::InvalidState;
  return _canvas.writeLevelBitmap(buf, len);
}
#endif

Status Device::panelReady() {
  // Contract A: after a refresh fault an explicit init()/reset is required.
  // Do not silently reinitialize the controller and continue with stale state.
  if (_health != Health::Ok) return Status::InvalidState;
  return Status::Ok;
}

Status Device::waitPending() {
  if (!_refresh_pending) return Status::Ok;
  Status st = _io.waitBusy(BUSY_TIMEOUT_MS);
  _refresh_pending = false;
  if (st != Status::Ok) _health = Health::NeedReset;
  return st;
}

Status Device::ensureMode(RefreshMode mode) {
  const uint8_t m = (uint8_t)mode;
  if (m != MODE_FULL && m != MODE_FULL_OTP && _current_mode == m) {
    return Status::Ok;
  }
  Status st = _controller.enterMode(_panel.wave[m]);
  if (st != Status::Ok) return st;
  _current_mode = m;
  return Status::Ok;
}

Status Device::writePlanes(const uint8_t* bw, const uint8_t* red) {
  Status st = _controller.writePlane(false, 0, 0, _panel.width, _panel.height, bw);
  if (st != Status::Ok) return st;
  return _controller.writePlane(true, 0, 0, _panel.width, _panel.height, red);
}

Status Device::refresh(RefreshMode mode, bool wait, bool* more) {
  if (more != nullptr) *more = false;
  if (!_allocated) {
    _probe.incInvalidArg();
    return Status::InvalidState;
  }
  const uint8_t m = (uint8_t)mode;
  if (m >= WAVE_MODE_COUNT) {
    _probe.incInvalidArg();
    return Status::InvalidArg;
  }

  const Wave& wave = _panel.wave[m];
  const bool otp = (m == MODE_FULL_OTP || m == MODE_PARTIAL_OTP);
  if (otp ? (wave.update_ctrl == 0u) : (wave.lut == nullptr)) {
    return Status::NotSupported;
  }

  Status st = panelReady();
  if (st != Status::Ok) return st;

  _probe.meta(&wave);
  _probe.lapBegin();

  const uint8_t* bw_plane = nullptr;
  const uint8_t* red_plane = nullptr;
  const bool has_frame = _refreshEngine.preDisplay(mode, &bw_plane, &red_plane);

  if (!has_frame) {
    // No activation refresh is issued and no panel write occurs. wait only
    // applies after an activation issued by this call, so pending panel BUSY
    // stays lazy for the next panel write. more reflects refresh progress only.
    if (more != nullptr) *more = _refreshEngine.morePending();
    return Status::Ok;
  }
  _probe.lap(PROBE_STAGE_MASK);

  st = waitPending();
  if (st != Status::Ok) return st;
  _probe.lap(PROBE_STAGE_ACTIVATE);

  st = ensureMode(mode);
  if (st != Status::Ok) return panelFail(st);

  st = writePlanes(bw_plane, red_plane);
  if (st != Status::Ok) return panelFail(st);
  _probe.lap(PROBE_STAGE_PLANE);

  _probe.combo(red_plane, bw_plane, _refreshEngine.fbSize());
  _probe.lapPrepare();

  _probe.timingBegin();
  st = _controller.refresh(wave);
  if (st != Status::Ok) {
    _probe.timingEnd();
    return panelFail(st);
  }
  _refresh_pending = true;
  _probe.lap(PROBE_STAGE_ACTIVATE);

  _refreshEngine.postDisplay(mode);
  _probe.lap(PROBE_STAGE_BUDGET);

  if (wait) {
    st = waitPending();
    if (st != Status::Ok) {
      _probe.timingEnd();
      return st;
    }
    _probe.lap(PROBE_STAGE_ACTIVATE);
  }
  _probe.timingEnd();
  _probe.incRefresh();

  if (more != nullptr) *more = _refreshEngine.morePending();
  return Status::Ok;
}

#if !GXEPD2_SSD16XX_1BPP
Status Device::calibPush(const uint8_t* black_mask, const uint8_t* white_mask) {
  if (!_allocated || black_mask == nullptr || white_mask == nullptr) {
    _probe.incInvalidArg();
    return Status::InvalidArg;
  }
  if (_panel.wave[MODE_PARTIAL].lut == nullptr) return Status::NotSupported;

  for (size_t i = 0; i < _refreshEngine.fbSize(); i++) {
    if ((black_mask[i] & white_mask[i]) != 0u) {
      _probe.incInvalidArg();
      return Status::InvalidArg;
    }
  }

  Status st = panelReady();
  if (st != Status::Ok) return st;
  st = waitPending();
  if (st != Status::Ok) return st;

  st = ensureMode(RefreshMode::Partial);
  if (st != Status::Ok) return panelFail(st);

  st = writePlanes(white_mask, black_mask);
  if (st != Status::Ok) return panelFail(st);

  st = _controller.refresh(_panel.wave[MODE_PARTIAL]);
  if (st != Status::Ok) return panelFail(st);
  _refresh_pending = true;
  return waitPending();
}
#endif

Status Device::wait() { return waitPending(); }

Status Device::powerOff() {
  Status st = waitPending();
  if (st != Status::Ok) return st;
  st = _controller.powerOff();
  _current_mode = MODE_NONE;
  return st;
}

Status Device::sleep() {
  Status st = waitPending();
  if (st != Status::Ok) return st;
  st = _controller.sleep();
  _current_mode = MODE_NONE;
  return st;
}

void Device::probeReset() { _probe.reset(); }

void Device::probeDump() { _probe.dump(); }

}  // namespace gxepd2_ssd16xx
