#include "ssd16xx_controller.h"

namespace gxepd2_ssd16xx {

static const uint32_t BUSY_TIMEOUT_MS = 4000u;

Ssd16xxController::Ssd16xxController(PanelIo& io, const PanelDesc& panel, Probe& probe)
    : _io(io), _panel(panel), _probe(probe), _power_is_on(false) {}

Status Ssd16xxController::activate(uint8_t control, bool wait) {
  Status st = _io.command(0x22, &control, 1);
  if (st != Status::Ok) return st;
  st = _io.command(0x20, nullptr, 0);
  if (st != Status::Ok) return st;
  return wait ? _io.waitBusy(BUSY_TIMEOUT_MS) : Status::Ok;
}

Status Ssd16xxController::init() {
  const PanelDesc& pd = _panel;
  _power_is_on = false;
  _io.reset();

  Status st = _io.command(0x12, nullptr, 0);  // SWRESET
  if (st != Status::Ok) return st;
  st = _io.waitBusy(BUSY_TIMEOUT_MS);
  if (st != Status::Ok) return st;

  const uint8_t doc[3] = {(uint8_t)((pd.mux - 1u) & 0xFFu), (uint8_t)((pd.mux - 1u) >> 8),
                          pd.scan_dir};
  st = _io.command(0x01, doc, sizeof(doc));
  if (st != Status::Ok) return st;
  st = _io.command(0x11, &pd.entry_mode, 1);
  if (st != Status::Ok) return st;
  st = _io.command(0x18, &pd.temp_sensor, 1);
  if (st != Status::Ok) return st;
  if (pd.update_ctrl_1[0] != 0u || pd.update_ctrl_1[1] != 0u) {
    st = _io.command(0x21, pd.update_ctrl_1, 2);
    if (st != Status::Ok) return st;
  }
  if ((pd.booster[0] | pd.booster[1] | pd.booster[2] | pd.booster[3]) != 0u) {
    st = _io.command(0x0C, pd.booster, 4);
    if (st != Status::Ok) return st;
  }
  return Status::Ok;
}

Status Ssd16xxController::enterMode(const Wave& wave) {
  Status st = init();
  if (st != Status::Ok) return st;

  if (wave.border != 0) {
    st = _io.command(0x3C, &wave.border, 1);
    if (st != Status::Ok) return st;
  }

  const bool otp = (wave.mode == MODE_FULL_OTP || wave.mode == MODE_PARTIAL_OTP);
  if (otp) {
    _power_is_on = false;
    return Status::Ok;
  }

  // 0xB1 = EN_CLK | LOAD_TEMP | LOAD_LUT | DIS_CLK (does not display)
  st = activate(0xB1, true);
  if (st != Status::Ok) return st;

  const uint8_t* lut = wave.lut;
  if (lut == nullptr) return Status::NotSupported;

  st = _io.command(0x32, lut, LUT_BYTES);
  if (st != Status::Ok) return st;
  st = _io.waitBusy(BUSY_TIMEOUT_MS);
  if (st != Status::Ok) return st;

  st = _io.command(0x3F, &lut[153], 1);
  if (st != Status::Ok) return st;
  st = _io.command(0x03, &lut[154], 1);
  if (st != Status::Ok) return st;
  st = _io.command(0x04, &lut[155], 3);
  if (st != Status::Ok) return st;
  st = _io.command(0x2C, &lut[158], 1);
  if (st != Status::Ok) return st;

  if (wave.mode != MODE_FULL) {
    const uint8_t opts[10] = {0};
    st = _io.command(0x37, opts, sizeof(opts));
    if (st != Status::Ok) return st;
    st = activate(0xC0, true);  // EN_CLK | EN_ANALOG, keep boost on
    if (st != Status::Ok) return st;
    _power_is_on = true;
  }
  return Status::Ok;
}

Status Ssd16xxController::refresh(const Wave& wave) {
  Status st = activate(wave.update_ctrl, false);
  if (st == Status::Ok) {
    _power_is_on = ((wave.update_ctrl & 0x03u) == 0u);
  }
  return st;
}

Status Ssd16xxController::windowSet(int x, int y, int w, int h) {
  const PanelDesc& pd = _panel;
  if ((x & 7) != 0) return Status::InvalidArg;
  if (x < 0 || y < 0 || w <= 0 || h <= 0) return Status::InvalidArg;
  if (x + w > (int)pd.width || y + h > (int)pd.height) return Status::InvalidArg;

  const int xs = x / 8;
  const int xe = (x + w - 1) / 8;
  const int ys = y;
  const int ye = y + h - 1;
  const bool y_up = (pd.entry_mode & 0x02u) != 0u;
  const int y_start = y_up ? ys : ye;
  const int y_end = y_up ? ye : ys;

  const uint8_t xa[2] = {(uint8_t)(xs & 0x3F), (uint8_t)(xe & 0x3F)};
  const uint8_t xc[1] = {(uint8_t)(xs & 0x3F)};
  const uint8_t ya[4] = {(uint8_t)(y_start & 0xFF), (uint8_t)((y_start >> 8) & 0x01),
                         (uint8_t)(y_end & 0xFF), (uint8_t)((y_end >> 8) & 0x01)};
  const uint8_t yc[2] = {(uint8_t)(y_start & 0xFF), (uint8_t)((y_start >> 8) & 0x01)};

  Status st = _io.command(0x44, xa, sizeof(xa));
  if (st != Status::Ok) return st;
  st = _io.command(0x45, ya, sizeof(ya));
  if (st != Status::Ok) return st;
  st = _io.command(0x4E, xc, sizeof(xc));
  if (st != Status::Ok) return st;
  return _io.command(0x4F, yc, sizeof(yc));
}

Status Ssd16xxController::writePlane(bool red, int x, int y, int w, int h, const uint8_t* buf) {
  if (buf == nullptr || w <= 0 || h <= 0) return Status::InvalidArg;
  Status st = windowSet(x, y, w, h);
  if (st != Status::Ok) {
    _probe.incInvalidArg();
    return st;
  }
  const size_t bytes = (size_t)((w + 7) / 8) * (size_t)h;
  st = _io.command(red ? 0x26 : 0x24, buf, bytes);
  if (st == Status::Ok) _probe.addBytes(bytes);
  return st;
}

Status Ssd16xxController::sleep() {
  const uint8_t mode = 0x01;
  Status st = _io.command(0x10, &mode, 1);
  _power_is_on = false;
  return st;
}

Status Ssd16xxController::powerOff() {
  Status st = Status::Ok;
  if (_power_is_on) {
    const uint8_t ctrl = 0x83;  // EN_CLK | DIS_ANALOG | DIS_CLK
    st = _io.command(0x22, &ctrl, 1);
    if (st == Status::Ok) st = _io.command(0x20, nullptr, 0);
    if (st == Status::Ok) st = _io.waitBusy(BUSY_TIMEOUT_MS);
  }
  _power_is_on = false;
  return st;
}

}  // namespace gxepd2_ssd16xx
