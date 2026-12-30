// Arduino-only panel I/O: GPIO, SPI bulk transfers, reset, BUSY polling, SPI trace.

#ifndef _GXEPD2_SSD16XX_IO_H_
#define _GXEPD2_SSD16XX_IO_H_

#include <Arduino.h>
#include <SPI.h>

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_config.h"
#include "ssd16xx_probe.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

class PanelIo {
 public:
  PanelIo(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst, int8_t busy, uint8_t busy_level,
          Probe& probe);

  // Configure DC/CS/RST/BUSY pins. The caller is responsible for SPI.begin().
  void begin();
  void reset();

  Status command(uint8_t c, const uint8_t* data, size_t len);
  // Poll BUSY until it leaves the active level; timeout_ms is a wall-clock
  // timeout using millis() so it is independent of micros() wrapping.
  Status waitBusy(uint32_t timeout_ms);

 private:
  void writeChunked(const uint8_t* data, size_t len);
  void traceCmd(uint8_t c);
  void traceData(const uint8_t* data, size_t len);

  SPIClass& _spi;
  SPISettings _settings;
  int8_t _cs;
  int8_t _dc;
  int8_t _rst;
  int8_t _busy;
  uint8_t _busy_level;
  Probe& _probe;
#if GXEPD2_SSD16XX_TX_BOUNCE_BYTES > 0
  uint8_t _tx_bounce[GXEPD2_SSD16XX_TX_BOUNCE_BYTES];
#endif
};

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_IO_H_
