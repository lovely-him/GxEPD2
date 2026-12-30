#include "ssd16xx_io.h"

#include <string.h>

#include "ssd16xx_util.h"

namespace gxepd2_ssd16xx {

#if GXEPD2_SSD16XX_TX_BOUNCE_BYTES > 0
static const size_t SPI_CHUNK = GXEPD2_SSD16XX_TX_BOUNCE_BYTES;
#else
static const size_t SPI_CHUNK = 4096;
#endif
static const uint32_t BUSY_RISE_TIMEOUT_MS = 10u;

// Portable bulk write: prefer ESP32's const transferBytes, then the const-tx
// three-argument transfer (e.g. Adafruit nRF52), else per-byte transfer.
template <typename T>
static auto bulkWriteImpl(T& spi, const uint8_t* data, size_t len, int)
    -> decltype(spi.transferBytes(data, (uint8_t*)nullptr, (uint32_t)len), void()) {
  spi.transferBytes(data, nullptr, (uint32_t)len);
}

template <typename T>
static auto bulkWriteImpl(T& spi, const uint8_t* data, size_t len, long)
    -> decltype(spi.transfer((void*)data, (void*)nullptr, (uint32_t)len), void()) {
  spi.transfer((void*)data, nullptr, (uint32_t)len);
}

template <typename T>
static void bulkWriteImpl(T& spi, const uint8_t* data, size_t len, ...) {
  for (size_t i = 0; i < len; i++) {
    (void)spi.transfer(data[i]);
  }
}

static void bulkWrite(SPIClass& spi, const uint8_t* data, size_t len) {
  bulkWriteImpl(spi, data, len, 0);
}

PanelIo::PanelIo(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst, int8_t busy, uint8_t busy_level,
                 Probe& probe)
    : _spi(spi),
      _settings(GXEPD2_SSD16XX_SPI_CLOCK_HZ, MSBFIRST, SPI_MODE0),
      _cs(cs),
      _dc(dc),
      _rst(rst),
      _busy(busy),
      _busy_level(busy_level),
      _probe(probe) {}

void PanelIo::begin() {
  if (_dc >= 0) {
    pinMode((uint8_t)_dc, OUTPUT);
    digitalWrite((uint8_t)_dc, HIGH);
  }
  if (_cs >= 0) {
    pinMode((uint8_t)_cs, OUTPUT);
    digitalWrite((uint8_t)_cs, HIGH);
  }
  if (_rst >= 0) {
    pinMode((uint8_t)_rst, OUTPUT);
    digitalWrite((uint8_t)_rst, HIGH);
  }
  if (_busy >= 0) {
    pinMode((uint8_t)_busy, INPUT);
  }
}

void PanelIo::reset() {
  if (_rst < 0) return;
  digitalWrite((uint8_t)_rst, HIGH);
  delay(20);
  digitalWrite((uint8_t)_rst, LOW);
  delay(10);
  digitalWrite((uint8_t)_rst, HIGH);
  delay(20);
}

void PanelIo::writeChunked(const uint8_t* data, size_t len) {
  _spi.beginTransaction(_settings);
  while (len > 0) {
    const size_t chunk = (len > SPI_CHUNK) ? SPI_CHUNK : len;
#if GXEPD2_SSD16XX_TX_BOUNCE_BYTES > 0
    memcpy(_tx_bounce, data, chunk);
    const uint8_t* tx = _tx_bounce;
#else
    const uint8_t* tx = data;
#endif
    if (_cs >= 0) digitalWrite((uint8_t)_cs, LOW);
    bulkWrite(_spi, tx, chunk);
    if (_cs >= 0) digitalWrite((uint8_t)_cs, HIGH);
    data += chunk;
    len -= chunk;
  }
  _spi.endTransaction();
}

Status PanelIo::command(uint8_t c, const uint8_t* data, size_t len) {
  if (data == nullptr && len != 0) return Status::InvalidArg;

  if (_dc >= 0) digitalWrite((uint8_t)_dc, LOW);
  traceCmd(c);
  writeChunked(&c, 1);
  if (len > 0) {
    if (_dc >= 0) digitalWrite((uint8_t)_dc, HIGH);
    traceData(data, len);
    writeChunked(data, len);
  }
  return Status::Ok;
}

Status PanelIo::waitBusy(uint32_t timeout_ms) {
  if (_busy < 0) return Status::Ok;
  const int active = (_busy_level == HIGH) ? 1 : 0;

  // Wait for the BUSY pulse to rise (no pulse = operation finished instantly).
  uint32_t start = millis();
  if (digitalRead((uint8_t)_busy) != active) {
    while (digitalRead((uint8_t)_busy) != active) {
      if ((uint32_t)(millis() - start) >= BUSY_RISE_TIMEOUT_MS) {
        return Status::Ok;
      }
      delayMicroseconds(5);
    }
  }

  // Wait for BUSY to release. Use millis() so timeouts are safe even when
  // a platform's micros() wraps (e.g. nRF52 DWT wraps at ~67 s).
  start = millis();
  while (digitalRead((uint8_t)_busy) == active) {
    if ((uint32_t)(millis() - start) > timeout_ms) {
      _probe.incBusyTimeout();
      return Status::Timeout;
    }
    delayMicroseconds(20);
  }
  return Status::Ok;
}

void PanelIo::traceCmd(uint8_t c) {
#if GXEPD2_SSD16XX_SPI_TRACE
  printLine("[SPI] C %02X\n", (unsigned)c);
#else
  (void)c;
#endif
}

void PanelIo::traceData(const uint8_t* data, size_t len) {
#if GXEPD2_SSD16XX_SPI_TRACE
  static uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
      crc ^= p[i];
      for (int k = 0; k < 8; k++) {
        crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
      }
    }
    return ~crc;
  }
  if (len > 32) {
    printLine("[SPI] D n=%u crc=%08X\n", (unsigned)len, (unsigned)crc32(data, len));
    return;
  }
  char buf[160];
  int pos = snprintf(buf, sizeof(buf), "[SPI] D n=%u", (unsigned)len);
  for (size_t i = 0; i < len && pos + 4 < (int)sizeof(buf); i++) {
    pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, " %02X", (unsigned)data[i]);
  }
  if (pos + 2 < (int)sizeof(buf)) {
    buf[pos++] = '\n';
    buf[pos] = '\0';
  }
  Serial.print(buf);
#else
  (void)data;
  (void)len;
#endif
}

}  // namespace gxepd2_ssd16xx
