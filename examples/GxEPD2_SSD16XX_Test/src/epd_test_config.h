#ifndef _EPD_TEST_CONFIG_H_
#define _EPD_TEST_CONFIG_H_

#include <ssd16xx/ssd16xx_config.h>

#ifndef EPD_PANEL_GDEY0154D67
#define EPD_PANEL_GDEY0154D67 0
#endif
#ifndef EPD_PANEL_GDEM0213B74WT
#define EPD_PANEL_GDEM0213B74WT 0
#endif

#if (EPD_PANEL_GDEY0154D67 + EPD_PANEL_GDEM0213B74WT) != 1
#error "Select exactly one panel: EPD_PANEL_GDEY0154D67 or EPD_PANEL_GDEM0213B74WT"
#endif

#ifndef EPD_TEST_FULL
#define EPD_TEST_FULL 1
#endif
#ifndef EPD_TEST_OTP
#define EPD_TEST_OTP 1
#endif
#ifndef EPD_TEST_PARTIAL
#define EPD_TEST_PARTIAL 1
#endif
#ifndef EPD_TEST_BENCH
#define EPD_TEST_BENCH 1
#endif
#if GXEPD2_SSD16XX_1BPP
#ifndef EPD_TEST_GRAY
#define EPD_TEST_GRAY 0
#endif
#ifndef EPD_TEST_VIDEO
#define EPD_TEST_VIDEO 0
#endif
#else
#ifndef EPD_TEST_GRAY
#define EPD_TEST_GRAY 1
#endif
#ifndef EPD_TEST_VIDEO
#define EPD_TEST_VIDEO 1
#endif
#endif
#ifndef EPD_TEST_CALIB
#define EPD_TEST_CALIB 0
#endif

#if GXEPD2_SSD16XX_1BPP && (EPD_TEST_GRAY || EPD_TEST_VIDEO || EPD_TEST_CALIB)
#error "GXEPD2_SSD16XX_1BPP supports only FULL/OTP/PARTIAL/BENCH tests"
#endif

#endif  // _EPD_TEST_CONFIG_H_
