// Probe implementation (compiled only when GXEPD2_SSD16XX_PROBE is enabled).

#include "ssd16xx_probe.h"

#if GXEPD2_SSD16XX_PROBE

#include <Arduino.h>
#include <string.h>

#include "ssd16xx_util.h"

namespace gxepd2_ssd16xx {

static inline uint32_t usDelta(uint32_t now, uint32_t start) {
#if defined(ARDUINO_ARCH_NRF52) || defined(NRF52_SERIES)
  // Adafruit nRF52 micros() with DWT enabled is CYCCNT/64, wrapping at 2^26 us.
  if (dwt_enabled() && now < start) {
    return now + 0x04000000UL - start;
  }
#endif
  return now - start;
}

static int waveTpSum(const Wave* w) {
  if (w == nullptr || w->lut == nullptr) return 0;
  int sum = 0;
  for (int n = 0; n < 12; n++) {
    const uint8_t* g = w->lut + 60 + n * 7;
    sum += g[0] + g[1] + g[3] + g[4];
  }
  return sum;
}

void Probe::reset() {
  memset(&_stats, 0, sizeof(_stats));
  _t0 = 0;
  _lap = 0;
}

void Probe::meta(const Wave* wave) {
#if GXEPD2_SSD16XX_PROBE_TIMING
  _stats.last.wave = wave;
#else
  (void)wave;
#endif
}

void Probe::timingBegin() {
#if GXEPD2_SSD16XX_PROBE_TIMING
  _t0 = micros();
#endif
}

void Probe::timingEnd() {
#if GXEPD2_SSD16XX_PROBE_TIMING
  _stats.last.duration_us = usDelta(micros(), _t0);
#endif
}

void Probe::lapBegin() {
#if GXEPD2_SSD16XX_PROBE_TIMING
  for (int i = 0; i < PROBE_STAGE_COUNT; i++) _stats.last.stage_us[i] = 0;
  _lap = micros();
#endif
}

void Probe::lap(uint8_t stage) {
#if GXEPD2_SSD16XX_PROBE_TIMING
  const uint32_t now = micros();
  if (stage < PROBE_STAGE_COUNT) {
    _stats.last.stage_us[stage] += usDelta(now, _lap);
  }
  _lap = now;
#else
  (void)stage;
#endif
}

void Probe::lapPrepare() {
#if GXEPD2_SSD16XX_PROBE_TIMING && GXEPD2_SSD16XX_PROBE_COMBO
  lap(PROBE_STAGE_PREPARE);
#endif
}

void Probe::combo(const uint8_t* prev, const uint8_t* fb, size_t bytes) {
#if GXEPD2_SSD16XX_PROBE_COMBO
  ProbeRefresh& r = _stats.last;
  r.bits = (uint32_t)bytes * 8u;
  r.combo[0] = r.combo[1] = r.combo[2] = r.combo[3] = 0;
  if (prev == nullptr || fb == nullptr) return;
  for (size_t i = 0; i < bytes; i++) {
    const unsigned p = prev[i];
    const unsigned f = fb[i];
    r.combo[0] += (uint32_t)__builtin_popcount(~(p | f) & 0xFFu);
    r.combo[1] += (uint32_t)__builtin_popcount(~p & f & 0xFFu);
    r.combo[2] += (uint32_t)__builtin_popcount(p & ~f & 0xFFu);
    r.combo[3] += (uint32_t)__builtin_popcount(p & f);
  }
#else
  (void)prev;
  (void)fb;
  (void)bytes;
#endif
}

void Probe::incRefresh() {
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  _stats.refresh++;
#endif
}

void Probe::incBusyTimeout() {
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  _stats.busy_timeout++;
#endif
}

void Probe::incSpiErr() {
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  _stats.spi_err++;
#endif
}

void Probe::incInvalidArg() {
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  _stats.invalid_arg++;
#endif
}

void Probe::addBytes(size_t n) {
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  _stats.bytes += (uint32_t)n;
#else
  (void)n;
#endif
}

void Probe::dump() {
#if GXEPD2_SSD16XX_PROBE_DUMP
  const ProbeRefresh* r = &_stats.last;
  const unsigned long stamp_ms = (unsigned long)millis();
#if GXEPD2_SSD16XX_PROBE_COUNTERS
  printLine("I (%lu) epd_probe: total refresh=%lu bytes=%lu busy_to=%lu spi_err=%lu inv_arg=%lu\n",
            stamp_ms, (unsigned long)_stats.refresh, (unsigned long)_stats.bytes,
            (unsigned long)_stats.busy_timeout, (unsigned long)_stats.spi_err,
            (unsigned long)_stats.invalid_arg);
#endif
#if GXEPD2_SSD16XX_PROBE_TIMING
  const Wave* wave = r->wave;
  printLine("I (%lu) epd_probe: last  wave=%s tp=%d 0x22=0x%02X 0x3C=0x%02X dur=%lu.%03lums\n",
            stamp_ms, (wave != nullptr && wave->name != nullptr) ? wave->name : "(none)",
            waveTpSum(wave), (wave != nullptr) ? (unsigned)wave->update_ctrl : 0u,
            (wave != nullptr) ? (unsigned)wave->border : 0u,
            (unsigned long)(r->duration_us / 1000u), (unsigned long)(r->duration_us % 1000u));
  printLine("I (%lu) epd_probe: stage mask=%lu plane=%lu prepare=%lu act=%lu budget=%lu us\n",
            stamp_ms, (unsigned long)r->stage_us[PROBE_STAGE_MASK],
            (unsigned long)r->stage_us[PROBE_STAGE_PLANE],
            (unsigned long)r->stage_us[PROBE_STAGE_PREPARE],
            (unsigned long)r->stage_us[PROBE_STAGE_ACTIVATE],
            (unsigned long)r->stage_us[PROBE_STAGE_BUDGET]);
#endif
#if GXEPD2_SSD16XX_PROBE_COMBO
  if (r->bits != 0u) {
    const unsigned p0 = (unsigned)(((uint64_t)r->combo[0] * 1000u) / r->bits);
    const unsigned p1 = (unsigned)(((uint64_t)r->combo[1] * 1000u) / r->bits);
    const unsigned p2 = (unsigned)(((uint64_t)r->combo[2] * 1000u) / r->bits);
    const unsigned p3 = (unsigned)(((uint64_t)r->combo[3] * 1000u) / r->bits);
    printLine("I (%lu) epd_probe: combo (0,0)=%u.%u%% (0,1)=%u.%u%% (1,0)=%u.%u%% (1,1)=%u.%u%%\n",
              stamp_ms, p0 / 10u, p0 % 10u, p1 / 10u, p1 % 10u, p2 / 10u, p2 % 10u, p3 / 10u,
              p3 % 10u);
  }
#endif
#endif  // GXEPD2_SSD16XX_PROBE_DUMP
}

}  // namespace gxepd2_ssd16xx

#endif  // GXEPD2_SSD16XX_PROBE
