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

#include "GxEPD2_154_D67.h"

GxEPD2_154_D67::GxEPD2_154_D67(int8_t cs, int8_t dc, int8_t rst, int8_t busy, SPIClass& spi)
    : GxEPD2_SSD16XX_Driver(cs, dc, rst, busy, HIGH, 10000000, WIDTH, HEIGHT, panel, hasColor,
                            hasPartialUpdate, hasFastPartialUpdate, spi,
                            GxEPD2_SSD16XX::PanelId::GDEY0154D67) {}
