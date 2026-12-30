// Internal type definitions for the GxEPD2 SSD16xx fast-refresh core.

#ifndef _GXEPD2_SSD16XX_TYPES_H_
#define _GXEPD2_SSD16XX_TYPES_H_

#include <stddef.h>
#include <stdint.h>

namespace gxepd2_ssd16xx {

// Refresh operation selected by the caller. Full modes resynchronize the
// entire panel; partial modes only process canvas differences.
enum class RefreshMode : uint8_t {
  Full = 0,        // custom full LUT, suppresses ghosting
  FullOtp = 1,     // controller OTP full waveform
  Partial = 2,     // custom 4-level partial waveform (multi-frame state machine)
  PartialOtp = 3,  // controller OTP partial waveform
};

// Result code returned by SSD16xx operations.
enum class Status : uint8_t {
  Ok = 0,
  InvalidArg,    // invalid level, mode, null pointer or overlapping masks
  InvalidSize,   // bitmap length does not match canvasBytes()
  NotSupported,  // panel has no waveform or feature for the request
  NoMem,         // canvas or refresh state allocation failed
  Timeout,       // panel BUSY did not release in time or drain did not converge
  InvalidState,  // driver not initialized, unallocated or panel dead
  IoError,       // SPI transfer failure
};

// Physical wire sizes and 4-level encoding constants.
static const uint8_t WAVE_BYTES = 159;      // panel waveform bytes (wire image)
static const uint8_t LUT_BYTES = 153;       // waveform LUT payload bytes
static const uint8_t LEVEL_STEP = 64;       // per-level grayscale dose step
static const uint8_t LEVEL_COUNT = 4;       // K/D/L/W levels
static const uint8_t WAVE_MODE_COUNT = 4;   // RefreshMode count

// 2bpp canvas levels, ordered from darkest to lightest.
enum Level : uint8_t {
  LEVEL_K = 0,
  LEVEL_D = 1,
  LEVEL_L = 2,
  LEVEL_W = 3,
};

// Internal mode index matching RefreshMode values.
enum WaveMode : uint8_t {
  MODE_FULL = 0,
  MODE_FULL_OTP = 1,
  MODE_PARTIAL = 2,
  MODE_PARTIAL_OTP = 3,
  MODE_COUNT = 4,
};

struct Wave {
  const char* name;
  const uint8_t* lut;  // 159-byte wire image, nullptr for OTP modes
  uint8_t update_ctrl; // 0x22 argument
  uint8_t border;      // 0x3C argument, 0 = do not send
  uint8_t mode;        // WaveMode
};

struct PanelDesc {
  const char* name;
  uint16_t width;
  uint16_t height;
  uint16_t mux;
  uint8_t scan_dir;
  uint8_t entry_mode;
  uint8_t temp_sensor;
  uint8_t booster[4];
  uint8_t update_ctrl_1[2];
  Wave wave[WAVE_MODE_COUNT];
  uint8_t dose[LEVEL_COUNT][LEVEL_COUNT];
};

extern const PanelDesc panel_gdey0154d67;
extern const PanelDesc panel_gdem0213b74wt;

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_TYPES_H_
