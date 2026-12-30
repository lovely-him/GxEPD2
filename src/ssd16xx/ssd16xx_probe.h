// Runtime probe: timing, counters and plane-combination statistics.
// All methods are no-ops when GXEPD2_SSD16XX_PROBE is disabled.

#ifndef _GXEPD2_SSD16XX_PROBE_H_
#define _GXEPD2_SSD16XX_PROBE_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

static const uint8_t PROBE_STAGE_MASK = 0;
static const uint8_t PROBE_STAGE_PLANE = 1;
static const uint8_t PROBE_STAGE_PREPARE = 2;
static const uint8_t PROBE_STAGE_ACTIVATE = 3;
static const uint8_t PROBE_STAGE_BUDGET = 4;
static const uint8_t PROBE_STAGE_COUNT = 5;

#if GXEPD2_SSD16XX_PROBE

struct ProbeRefresh {
  const Wave* wave;
  uint32_t duration_us;
  uint32_t stage_us[PROBE_STAGE_COUNT];
  uint32_t combo[4];
  uint32_t bits;
};

struct ProbeStats {
  uint32_t refresh;
  uint32_t bytes;
  uint32_t busy_timeout;
  uint32_t spi_err;
  uint32_t invalid_arg;
  ProbeRefresh last;
};

class Probe {
 public:
  void reset();
  void meta(const Wave* wave);
  void timingBegin();
  void timingEnd();
  void lapBegin();
  void lap(uint8_t stage);
  void lapPrepare();
  void combo(const uint8_t* prev, const uint8_t* fb, size_t bytes);
  void incRefresh();
  void incBusyTimeout();
  void incSpiErr();
  void incInvalidArg();
  void addBytes(size_t n);
  void dump();

 private:
  ProbeStats _stats;
  uint32_t _t0;
  uint32_t _lap;
};

#else

class Probe {
 public:
  inline void reset() {}
  inline void meta(const Wave*) {}
  inline void timingBegin() {}
  inline void timingEnd() {}
  inline void lapBegin() {}
  inline void lap(uint8_t) {}
  inline void lapPrepare() {}
  inline void combo(const uint8_t*, const uint8_t*, size_t) {}
  inline void incRefresh() {}
  inline void incBusyTimeout() {}
  inline void incSpiErr() {}
  inline void incInvalidArg() {}
  inline void addBytes(size_t) {}
  inline void dump() {}
};

#endif  // GXEPD2_SSD16XX_PROBE

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_PROBE_H_
