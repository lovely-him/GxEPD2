// GxEPD2 SSD16xx fast-refresh core configuration.
// All options can be overridden with build flags (-D...).

#ifndef _GXEPD2_SSD16XX_CONFIG_H_
#define _GXEPD2_SSD16XX_CONFIG_H_

// Compile-time 1bpp monochrome mode.
// 0: full 4-level (2bpp) engine with legacy 1bpp compatibility API.
// 1: 1bpp canvas/engine (K/W only) with all four refresh modes (Full, FullOtp,
//    Partial, PartialOtp). The 2bpp/4-level extension APIs are not declared in
//    this mode; 1bpp data is written through writeImage()/writeImagePart() and
//    the other existing 1bpp driver methods.
#ifndef GXEPD2_SSD16XX_1BPP
#define GXEPD2_SSD16XX_1BPP 0
#endif

// Master switch for runtime instrumentation. When 0, probe methods compile to
// no-ops and the timing/counter switches below are forced off.
#ifndef GXEPD2_SSD16XX_PROBE
#define GXEPD2_SSD16XX_PROBE 0
#endif

#if GXEPD2_SSD16XX_PROBE
// Record last refresh duration and per-stage timings in microseconds.
#ifndef GXEPD2_SSD16XX_PROBE_TIMING
#define GXEPD2_SSD16XX_PROBE_TIMING 1
#endif
// Count refresh operations, SPI bytes, BUSY timeouts, SPI errors and invalid
// arguments.
#ifndef GXEPD2_SSD16XX_PROBE_COUNTERS
#define GXEPD2_SSD16XX_PROBE_COUNTERS 1
#endif
#else
#undef GXEPD2_SSD16XX_PROBE_TIMING
#define GXEPD2_SSD16XX_PROBE_TIMING 0
#undef GXEPD2_SSD16XX_PROBE_COUNTERS
#define GXEPD2_SSD16XX_PROBE_COUNTERS 0
#endif

// Collect per-plane 2-bit combination statistics ((0,0), (0,1), (1,0), (1,1));
// requires GXEPD2_SSD16XX_PROBE; enable PROBE_DUMP to print the result.
#ifndef GXEPD2_SSD16XX_PROBE_COMBO
#define GXEPD2_SSD16XX_PROBE_COMBO 0
#endif

// Format and print probe statistics through Serial in probeDump().
#ifndef GXEPD2_SSD16XX_PROBE_DUMP
#define GXEPD2_SSD16XX_PROBE_DUMP 0
#endif

// Print command/data trace lines ("[SPI] C/D") for comparison with the
// reference implementation (spi-diff). Produces verbose output and is slow.
#ifndef GXEPD2_SSD16XX_SPI_TRACE
#define GXEPD2_SSD16XX_SPI_TRACE 0
#endif

// Number of custom Partial refresh frames between white maintenance scans.
// 0 merges white maintenance into every active frame; less than 256.
#ifndef GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD
#define GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD 8
#endif

// SPI clock in Hz. Platforms must override this when their SPI controller has
// a lower limit (e.g. nRF52840 SPIM2/SPI1 uses 8 MHz).
#ifndef GXEPD2_SSD16XX_SPI_CLOCK_HZ
#define GXEPD2_SSD16XX_SPI_CLOCK_HZ 20000000UL
#endif

// Optional RAM TX staging buffer size in bytes for DMA masters that cannot read
// flash/const data directly (e.g. nRF52840 SPIM EasyDMA). When > 0, transfers
// are chunked to this size and copied into the buffer before transmission;
// 0 disables staging and uses full chunks from the source pointer.
#ifndef GXEPD2_SSD16XX_TX_BOUNCE_BYTES
#define GXEPD2_SSD16XX_TX_BOUNCE_BYTES 0
#endif

// Selection hook for calibrated custom Partial waveform variants. The built-in
// tables implement the default single-frame (1) sequence; override together
// with a matching table in ssd16xx_panels.cpp when adding calibrated variants.
#ifndef GXEPD2_SSD16XX_PARTIAL_FRAMES_1
#define GXEPD2_SSD16XX_PARTIAL_FRAMES_1 1
#endif

#endif  // _GXEPD2_SSD16XX_CONFIG_H_
