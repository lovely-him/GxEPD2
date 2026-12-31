// GxEPD2 SSD16xx fast-refresh public interface (Arduino framework, portable).
//
// Supports SSD1680 (GDEM0213B74WT) and SSD1681 (GDEY0154D67) panels.
// The legacy GxEPD2 1bpp API defaults to OTP refresh modes and merges 1bpp
// bitmaps into the internal 2bpp canvas. The extension API exposes a full 2bpp
// K/D/L/W target canvas, explicit refresh modes, calibration, change counters
// and an optional runtime probe.
//
// A driver instance owns its canvas and refresh buffers, allocated by init().
// Calls are not thread-safe; do not call into the same instance concurrently.
// Extension methods consume input buffers synchronously and never retain
// pointers supplied by the caller. A hard refresh fault (BUSY timeout, SPI or
// controller failure) makes isReady() false and requires init() to reset the
// panel and buffers before further use; a BUSY timeout does not roll back the
// state committed by a refresh command that was already accepted.
//
// When GXEPD2_SSD16XX_1BPP is set to 1, the canvas is a 1bpp K/W canvas and
// existing writeImage()/writeImagePart()/writeScreenBuffer() methods are the
// 1bpp data entry points. The 2bpp/4-level extension methods (fillLevel,
// writeLevelBitmap, calibPush, canvasStrideLevel, canvasBytes) are
// intentionally not declared in that build.

#ifndef _GxEPD2_SSD16XX_H_
#define _GxEPD2_SSD16XX_H_

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

#include "GxEPD2_EPD.h"
#include "ssd16xx/ssd16xx_config.h"
#include "ssd16xx/ssd16xx_types.h"

namespace GxEPD2_SSD16XX {

using RefreshMode = gxepd2_ssd16xx::RefreshMode;
using Status = gxepd2_ssd16xx::Status;

enum class PanelId : uint8_t {
  GDEY0154D67 = 0,
  GDEM0213B74WT = 1,
};

}  // namespace GxEPD2_SSD16XX

namespace gxepd2_ssd16xx {
class Device;
}

// Unified GxEPD2/SSD16xx driver. Normally instantiated through the
// panel-specific classes GxEPD2_213_B74 or GxEPD2_154_D67. Call init() before
// drawing; init() allocates the buffers and panel_id selects the descriptor
// providing panel geometry and LUTs. Use isReady() to detect allocation failure.
class GxEPD2_SSD16XX_Driver : public GxEPD2_EPD {
 public:
  GxEPD2_SSD16XX_Driver(int8_t cs, int8_t dc, int8_t rst, int8_t busy, int8_t busy_level,
                        uint32_t busy_timeout, uint16_t w, uint16_t h, GxEPD2::Panel p, bool c,
                        bool pu, bool fpu, SPIClass &spi, GxEPD2_SSD16XX::PanelId panel_id);
  GxEPD2_SSD16XX_Driver(const GxEPD2_SSD16XX_Driver &other);
  ~GxEPD2_SSD16XX_Driver();

  // GxEPD2_EPD interface (legacy 1bpp API, defaults to OTP refresh modes)
  void init(uint32_t serial_diag_bitrate = 0) override;
  void init(uint32_t serial_diag_bitrate, bool initial, uint16_t reset_duration = 20,
            bool pulldown_rst_mode = false) override;
  void clearScreen(uint8_t value = 0xFF) override;
  void writeScreenBuffer(uint8_t value = 0xFF) override;
  void writeScreenBufferAgain(uint8_t value = 0xFF) override;
  void writeImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h,
                  bool invert = false, bool mirror_y = false, bool pgm = false) override;
  void writeImageForFullRefresh(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w,
                                int16_t h, bool invert = false, bool mirror_y = false,
                                bool pgm = false) override;
  void writeImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap,
                      int16_t h_bitmap, int16_t x, int16_t y, int16_t w, int16_t h,
                      bool invert = false, bool mirror_y = false, bool pgm = false) override;
  void writeImageAgain(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h,
                       bool invert = false, bool mirror_y = false, bool pgm = false) override;
  void writeImagePartAgain(const uint8_t bitmap[], int16_t x_part, int16_t y_part,
                           int16_t w_bitmap, int16_t h_bitmap, int16_t x, int16_t y, int16_t w,
                           int16_t h, bool invert = false, bool mirror_y = false,
                           bool pgm = false) override;
  void writeImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w,
                  int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void writeImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part,
                      int16_t w_bitmap, int16_t h_bitmap, int16_t x, int16_t y, int16_t w,
                      int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void writeNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w,
                   int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void drawImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h,
                 bool invert = false, bool mirror_y = false, bool pgm = false);
  void drawImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap,
                     int16_t h_bitmap, int16_t x, int16_t y, int16_t w, int16_t h,
                     bool invert = false, bool mirror_y = false, bool pgm = false);
  void drawImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w,
                 int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void drawImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part,
                     int16_t w_bitmap, int16_t h_bitmap, int16_t x, int16_t y, int16_t w,
                     int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void drawNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w,
                  int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
  void refresh(bool partial_update_mode = false) override;
  void refresh(int16_t x, int16_t y, int16_t w, int16_t h) override;
  void powerOff() override;
  void hibernate() override;

  // Extension API: explicit refresh modes, change counters and calibration.
  // Unless noted, methods return Status::InvalidState before init().

#if !GXEPD2_SSD16XX_1BPP
  // Fill the complete 2bpp target canvas with one level:
  //   0 = K (black), 1 = D (dark gray), 2 = L (light gray), 3 = W (white).
  // Returns InvalidArg if level > 3.
  GxEPD2_SSD16XX::Status fillLevel(uint8_t level);

  // Replace the complete 2bpp target canvas. The bitmap is row-major with
  // canvasStrideLevel() bytes per row, 4 pixels per byte and 2 bits per pixel
  // (MSB first: bits 7:6 are the first pixel of the byte). len must equal
  // canvasBytes(). The data is copied; no panel I/O occurs until a refresh.
  GxEPD2_SSD16XX::Status writeLevelBitmap(const uint8_t* buf, size_t len);
#endif

  // Advance one step of a refresh using the selected mode:
  //   Full        custom full-waveform LUT
  //   FullOtp     controller OTP full waveform
  //   Partial     custom 4-level partial waveform (multi-frame state machine)
  //   PartialOtp  controller OTP partial waveform
  // wait controls only the wait after the panel activation issued by this
  // call: wait=true blocks until that BUSY releases; wait=false returns after
  // launching it and leaves completion pending. Before writing planes for a
  // later frame the driver always waits for the previous activation if needed,
  // independent of wait. If no frame is issued, wait performs no panel wait.
  // more reports refresh-engine progress only: true while another frame/budget
  // step is required. It is independent of wait and of pending panel BUSY. In
  // particular, a wait=false final step can return more=false while the panel
  // activation is still busy; the next plane-writing refresh, powerOff(),
  // sleep() or drain() waits for it first. Call until more is false (or use
  // drain() to also wait for panel completion). Returns InvalidArg for an
  // invalid mode, Timeout on BUSY timeout, and the device status on other
  // failures.
  GxEPD2_SSD16XX::Status refreshStep(GxEPD2_SSD16XX::RefreshMode mode, bool wait,
                                     bool* more = nullptr);

  // Run refreshStep(mode, true, &more) until no more refresh frames remain,
  // then wait for any panel activation still pending (for example one left by
  // an earlier wait=false step). Returns Timeout if the state machine does not
  // converge within 1000 steps or if the final panel wait times out.
  GxEPD2_SSD16XX::Status drain(GxEPD2_SSD16XX::RefreshMode mode);

#if !GXEPD2_SSD16XX_1BPP
  // Calibration/debug helper: drive one custom Partial scan directly from two
  // 1bpp panel-plane masks. Each mask is ((canvasWidth() + 7) / 8) *
  // canvasHeight() bytes, row-major, MSB first. Masks must be disjoint
  // ((black_mask[i] & white_mask[i]) == 0); white_mask drives the BW plane and
  // black_mask drives the RED plane. It does not update the canvas or the
  // refresh state; do not use it as a normal display path.
  // Returns InvalidArg for null/overlapping masks, NotSupported if the panel
  // has no custom Partial waveform.
  GxEPD2_SSD16XX::Status calibPush(const uint8_t* black_mask, const uint8_t* white_mask);
#endif

  // Cumulative count of pixel changes processed by partial/partial-OTP scans
  // since init() or the last full refresh; saturates at UINT32_MAX. Returns 0
  // before init().
  uint32_t partialChanges() const;

  // Canvas dimensions; 0 before successful init().
  uint16_t canvasWidth() const;
  uint16_t canvasHeight() const;
#if !GXEPD2_SSD16XX_1BPP
  // 2bpp canvas geometry: canvasStrideLevel() is the row stride in bytes,
  // canvasBytes() equals canvasStrideLevel() * canvasHeight().
  uint16_t canvasStrideLevel() const;
  size_t canvasBytes() const;
#endif

  // True when the driver is allocated and no hard refresh fault requires init().
  bool isReady() const;

  // Panel descriptor name, e.g. "GDEM0213B74WT" or "GDEY0154D67".
  const char* panelName() const;

  // Probe helpers. Both are no-ops when GXEPD2_SSD16XX_PROBE is disabled;
  // probeDump() prints only when GXEPD2_SSD16XX_PROBE_DUMP is enabled.
  void probeReset();
  void probeDump();

 private:
  gxepd2_ssd16xx::Device* _device;
  GxEPD2_SSD16XX::PanelId _panel_id;

  void allocateDevice();
  bool ensureReady();
  void fillCanvasByte(uint8_t value);
  void mergeImage1bpp(const uint8_t* bitmap, int16_t x_part, int16_t y_part, int16_t w_bitmap,
                      int16_t h_bitmap, int16_t x, int16_t y, int16_t w, int16_t h, bool invert,
                      bool mirror_y, bool pgm);
  void legacyFullRefresh();
  void legacyPartialRefresh();
};

#endif  // _GxEPD2_SSD16XX_H_
