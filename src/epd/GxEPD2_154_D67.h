// Display Library for SPI e-paper panels from Dalian Good Display and boards from Waveshare.
// Requires HW SPI and Adafruit_GFX. Caution: the e-paper panels require 3.3V supply AND data lines!
//
// based on Demo Example from Good Display, available here: http://www.e-paper-display.com/download_detail/downloadsId=806.html
// Panel: GDEH0154D67 : http://www.e-paper-display.com/products_detail/productId=455.html
// Controller : SSD1681 : http://www.e-paper-display.com/download_detail/downloadsId=825.html
//
// Author: Jean-Marc Zingg
//
// Version: see library.properties
//
// Library: https://github.com/ZinggJM/GxEPD2

#ifndef _GxEPD2_154_D67_H_
#define _GxEPD2_154_D67_H_

#include "../GxEPD2_EPD.h"
#include "../GxEPD2_SSD16XX.h"

// Legacy GxEPD2 1bpp behaviour and the SSD16xx extension API are inherited from
// GxEPD2_SSD16XX_Driver.
class GxEPD2_154_D67 : public GxEPD2_SSD16XX_Driver {
 public:
  // attributes
  static const uint16_t WIDTH = 200;
  static const uint16_t HEIGHT = 200;
  static const GxEPD2::Panel panel = GxEPD2::GDEH0154D67;
  static const bool hasColor = false;
  static const bool hasPartialUpdate = true;
  static const bool hasFastPartialUpdate = true;
  static const uint16_t power_on_time = 100;       // ms
  static const uint16_t power_off_time = 150;      // ms
  static const uint16_t full_refresh_time = 2600;  // ms
  static const uint16_t partial_refresh_time = 500;  // ms

  GxEPD2_154_D67(int8_t cs, int8_t dc, int8_t rst, int8_t busy, SPIClass& spi);
};

#endif  // _GxEPD2_154_D67_H_
