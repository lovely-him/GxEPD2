// Display Library for SPI e-paper panels from Dalian Good Display and boards from Waveshare.
// Requires HW SPI and Adafruit_GFX. Caution: the e-paper panels require 3.3V supply AND data lines!
//
// based on Demo Example from Good Display, available here: http://www.e-paper-display.com/download_detail/downloadsId=806.html
// Panel: GDEM0213B74 : https://www.good-display.com/product/375.html
// Controller : SSD1680 : https://www.good-display.com/companyfile/101.html
//
// Author: Jean-Marc Zingg
//
// Version: see library.properties
//
// Library: https://github.com/ZinggJM/GxEPD2

#ifndef _GxEPD2_213_B74_H_
#define _GxEPD2_213_B74_H_

#include "../GxEPD2_EPD.h"
#include "../GxEPD2_SSD16XX.h"

// Legacy GxEPD2 1bpp behaviour and the SSD16xx extension API are inherited from
// GxEPD2_SSD16XX_Driver. WIDTH is the controller RAM width (128); the extension
// canvas uses the panel visible width 122 from the SSD16xx panel descriptor.
class GxEPD2_213_B74 : public GxEPD2_SSD16XX_Driver {
 public:
  // attributes
  static const uint16_t WIDTH = 128;
  static const uint16_t HEIGHT = 250;
  static const GxEPD2::Panel panel = GxEPD2::GDEM0213B74;
  static const bool hasColor = false;
  static const bool hasPartialUpdate = true;
  static const bool hasFastPartialUpdate = true;
  static const uint16_t power_on_time = 100;       // ms
  static const uint16_t power_off_time = 150;      // ms
  static const uint16_t full_refresh_time = 3600;  // ms
  static const uint16_t partial_refresh_time = 500;  // ms

  GxEPD2_213_B74(int16_t cs, int16_t dc, int16_t rst, int16_t busy, SPIClass& spi);
};

#endif  // _GxEPD2_213_B74_H_
