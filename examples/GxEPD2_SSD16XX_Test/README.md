# GxEPD2 SSD16xx Test (ESP32-S3 / nRF52840, PlatformIO)

Port of `ssd16xx_epaper/examples/esp32s3_epaper_test` to the GxEPD2 SSD16xx
driver. It runs the same test categories: FULL, FULL_OTP, PARTIAL, PARTIAL_OTP,
BENCH, GRAY, VIDEO and optional CALIB, with probe timing/counter output.

## Hardware / wiring

### ESP32-S3

Same as the ESP-IDF reference (`EPD_CONFIG_ESP32S3_GDEY0154`):

| Signal | GPIO |
|---|---|
| BUSY | 3 |
| RST | 46 |
| DC | 9 |
| CS | 10 |
| SCLK | 11 |
| MOSI | 12 |

SPI2 (FSPI) at 20 MHz, BUSY active high. The example calls
`SPI.begin(SCLK, -1, MOSI, -1)` and lets the driver control CS/DC/RST.

### nRF52840 nodara

Pins come from `variants/nrf52840/nodara/variant.h`:

| Signal | Pin | Notes |
|---|---|---|
| BUSY | P0.03 | active high |
| RST | P0.02 | |
| DC | P0.28 | |
| CS | P0.30 | |
| SCLK | P0.31 | |
| MOSI | P0.29 | MISO not used |
| PWR | P1.10 | active low rail enable |

The panel uses `SPI1` (hardware SPIM2, max 8 MHz) at 8 MHz. `setup()` drives PWR
low and waits 100 ms for the rail to settle, and enables the DWT cycle counter
so `micros()` provides microsecond resolution for probe/BENCH timing. On exit
the example hibernates the panel, releases SPI, drives the panel pins low and
then turns PWR off. The LoRa radio uses the other SPI controller and the QSPI
flash is a separate interface on this board.

## Environments

| Environment | Platform | Panel |
|---|---|---|
| `gdem0213b74wt` | ESP32-S3 | GDEM0213B74WT (122x250 visible, SSD1680), default |
| `gdey0154d67` | ESP32-S3 | GDEY0154D67 (200x200, SSD1681) |
| `gdem0213b74wt_bench` | ESP32-S3 | BENCH phase only (development helper) |
| `gdem0213b74wt_nrf52840` | nRF52840 nodara | GDEM0213B74WT (122x250 visible, SSD1680) |
| `gdey0154d67_nrf52840` | nRF52840 nodara | GDEY0154D67 (200x200, SSD1681) |
| `gdem0213b74wt_1bpp` | ESP32-S3 | 1bpp mono, GDEM0213B74WT |
| `gdey0154d67_1bpp` | ESP32-S3 | 1bpp mono, GDEY0154D67 |
| `gdem0213b74wt_nrf52840_1bpp` | nRF52840 nodara | 1bpp mono, GDEM0213B74WT |
| `gdey0154d67_nrf52840_1bpp` | nRF52840 nodara | 1bpp mono, GDEY0154D67 |

```sh
# ESP32-S3 build/upload
pio run -e gdem0213b74wt
pio run -e gdem0213b74wt -t upload --upload-port /dev/ttyACM0

# nRF52840 build/upload (nrfutil serial DFU, auto-detected port)
pio run -e gdem0213b74wt_nrf52840
pio run -e gdem0213b74wt_nrf52840 -t upload
```

On nRF52840 the Adafruit core maps `SPI1` to SPIM2, which is limited to 8 MHz.
`GXEPD2_SSD16XX_TX_BOUNCE_BYTES=1024` stages transmit chunks in RAM because
SPIM EasyDMA cannot read flash/resident `const` buffers; this costs 1 KB of RAM.
The nRF environments disable video (`EPD_TEST_VIDEO=0`).

Configuration macros (defaults in `src/epd_test_config.h`):
`EPD_TEST_FULL`, `EPD_TEST_OTP`, `EPD_TEST_PARTIAL`, `EPD_TEST_BENCH` default
to 1; `EPD_TEST_GRAY` and `EPD_TEST_VIDEO` default to 1 in 4-level builds and
0 in 1bpp builds; `EPD_TEST_CALIB` defaults to 0.
Probe (`GXEPD2_SSD16XX_PROBE*`) is enabled by `platformio.ini` build flags.
`GXEPD2_SSD16XX_SPI_TRACE=1` enables the `[SPI] C/D` trace used by `spi-diff`.
On nRF52840 USB CDC, a serial capture tool must assert DTR to see output.

## Optional image/video assets

As in the ESP-IDF example, assets are optional and not committed:

- `image/gray_image.h` - generated 2bpp gray image; resolution must match the
  active panel (122x250 for GDEM0213B74WT, 200x200 for GDEY0154D67).
- `video/video_bw_info.h`, `video/video_gray_info.h` and the raw 2bpp frame
  partitions `video_bw` / `video_gray` from `partitions.csv` (ESP32-S3 16 MB
  flash only; disabled on nRF52840).

Generate assets with `ssd16xx_epaper/tools/media2epd`; `extra_script.py` adds
the `image/` and `video/` include dirs when the files exist. For ESP32-S3,
flash video partitions manually at `0x210000` (`video_bw.bin`) and `0x908000`
(`video_gray.bin`):

```sh
python "$HOME/.platformio/packages/tool-esptoolpy/esptool.py" --chip esp32s3 \
  --port /dev/ttyACM0 --baud 921600 write_flash \
  0x210000 video_bw.bin 0x908000 video_gray.bin
```

Panel-specific assets are required; regenerate them when switching panels.

## 1bpp mono build

Define `-DGXEPD2_SSD16XX_1BPP=1` to compile the driver in 1bpp K/W mode:

- the canvas is a 1bpp K/W buffer (`1` = white, `0` = black, MSB first);
- existing `writeImage()`, `writeImagePart()`, `writeScreenBuffer()` and
  `GxEPD2_BW` remain the 1bpp data entry points - no new 1bpp API is added;
- all four refresh modes remain selectable: `Full`, `FullOtp`, `Partial`,
  `PartialOtp`; the old no-argument `refresh()` API still defaults to the
  original OTP modes;
- custom `Full` and `Partial` (InkBoy-style 4 bit per-pixel counters) are both
  supported, including asynchronous `refreshStep(..., wait=false, ...)`;
  `more` reports only remaining refresh-engine frames/budget, independent of
  `wait` and pending panel BUSY; a final `wait=false` step may return
  `more=false` while the panel is still busy, and the next plane-writing
  refresh, `powerOff()`, `sleep()` or `drain()` waits for it first;
- white maintenance (`GXEPD2_SSD16XX_WHITE_MAINT_THRESHOLD`) is retained;
- the 2bpp/4-level extension methods (`fillLevel`, `writeLevelBitmap`,
  `calibPush`, `canvasStrideLevel`, `canvasBytes`) are not declared in this
  build; calling them is a compile error;
- a hard refresh fault (BUSY timeout, SPI/controller failure) marks the device
  not ready; the caller must call `init()` again before continuing (the
  canvas/counters are reset to white and content must be redrawn).

The example's `*_1bpp` environments build this test program in 1bpp mode. The
same binary FULL/FULL_OTP/PARTIAL/PARTIAL_OTP/BENCH phases run (drawing through
`writeImage`); GRAY, VIDEO and CALIB are compiled out because they require the
2bpp/4-level APIs.

```sh
pio run -e gdem0213b74wt_nrf52840_1bpp
pio run -e gdem0213b74wt_nrf52840_1bpp -t upload
```

## Using the driver

The legacy GxEPD2 1bpp API (`GxEPD2_BW`, `writeImage`, `refresh`) keeps the
previous OTP full/partial behavior. Use the explicit extension API on
`display.epd2` (or on a directly constructed driver) for custom fast refresh:

```cpp
epd.fillLevel(3);                       // K=0 D=1 L=2 W=3
epd.writeLevelBitmap(bitmap2bpp, len);  // 2bpp, 4 px/byte, MSB first
bool more;
do {
  epd.refreshStep(GxEPD2_SSD16XX::RefreshMode::Partial, true, &more);
} while (more);
```

Available modes: `Full`, `FullOtp`, `Partial`, `PartialOtp`. `refreshStep()`'s
`wait` only controls whether the activation issued by that call is waited for;
`more` reports only remaining refresh progress. A `wait=false` final step can
return `more=false` before panel BUSY ends; use `wait=true` on the final call or
`drain()` when the caller needs the panel to be idle before returning. Other
extension methods: `drain()`, `calibPush()`, `partialChanges()`, `canvasWidth/Height()`,
`canvasStrideLevel()`, `canvasBytes()`, `isReady()`, `panelName()`,
`probeReset()`, `probeDump()`. See `src/GxEPD2_SSD16XX.h` and
`src/ssd16xx/ssd16xx_config.h` for buffer layouts, return statuses and build
options.

## Scope and limitations

- Verified on ESP32-S3 and nRF52840 nodara only; other Arduino cores are not
  tested.
- nRF52840 video playback is disabled: the example uses the ESP32 partition
  table and does not integrate nodara's QSPI flash as video partitions.
- On nRF52840, SPI1/SPIM2 limits the panel clock to 8 MHz; use a bounce buffer
  for all const flash source data.
- The example exercises the extension API. Standard GxEPD2 legacy 1bpp usage is
  supported by the same driver through the `GxEPD2_BW` wrapper.
