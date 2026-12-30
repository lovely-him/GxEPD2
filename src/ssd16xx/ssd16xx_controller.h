// SSD1680 / SSD1681 command protocol layer.

#ifndef _GXEPD2_SSD16XX_CONTROLLER_H_
#define _GXEPD2_SSD16XX_CONTROLLER_H_

#include <stddef.h>
#include <stdint.h>

#include "ssd16xx_io.h"
#include "ssd16xx_probe.h"
#include "ssd16xx_types.h"

namespace gxepd2_ssd16xx {

class Ssd16xxController {
 public:
  Ssd16xxController(PanelIo& io, const PanelDesc& panel, Probe& probe);

  Status init();
  Status enterMode(const Wave& wave);
  Status refresh(const Wave& wave);
  Status writePlane(bool red, int x, int y, int w, int h, const uint8_t* buf);
  Status sleep();
  Status powerOff();

 private:
  Status activate(uint8_t control, bool wait);
  Status windowSet(int x, int y, int w, int h);

  PanelIo& _io;
  const PanelDesc& _panel;
  Probe& _probe;
  bool _power_is_on;
};

}  // namespace gxepd2_ssd16xx

#endif  // _GXEPD2_SSD16XX_CONTROLLER_H_
