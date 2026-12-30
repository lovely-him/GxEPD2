// Small Arduino-only helpers shared by the SSD16xx HAL/probe layers.

#ifndef _GXEPD2_SSD16XX_UTIL_H_
#define _GXEPD2_SSD16XX_UTIL_H_

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

namespace gxepd2_ssd16xx {

// Portable replacement for Serial.printf (not available on every Arduino core).
inline void printLine(const char* fmt, ...) {
  char buf[224];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Serial.print(buf);
}

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_UTIL_H_
