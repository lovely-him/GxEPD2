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

#include "GxEPD2_213_B74.h"

GxEPD2_213_B74::GxEPD2_213_B74(int16_t cs, int16_t dc, int16_t rst, int16_t busy, SPIClass& spi)
    : GxEPD2_SSD16XX_Driver((int8_t)cs, (int8_t)dc, (int8_t)rst, (int8_t)busy, HIGH, 10000000,
                            WIDTH, HEIGHT, panel, hasColor, hasPartialUpdate,
                            hasFastPartialUpdate, spi, GxEPD2_SSD16XX::PanelId::GDEM0213B74WT) {}
