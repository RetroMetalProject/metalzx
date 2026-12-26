// SPDX-License-Identifier: GPL-3.0-or-later
//
// The part of fabgl's fabutils.cpp that its keyboard and mouse drivers use, for ESPectrum on the Pi;
// the rest of that file is ESP32 hardware (ADC, SPIFFS, SD over SPI, eFuse, APLL), not
// built. Copied unchanged from ESPectrum v1.4.15's components/fabgl/src/fabutils.cpp (lines 65-99 and
// 140-143): FabGL, Copyright (c) 2019-2022 Fabrizio Di Vittorio, GPL-3.0-or-later.

#include "fabutils.h"

namespace fabgl {

TimeOut::TimeOut()
  : m_start(esp_timer_get_time())
{
}


bool TimeOut::expired(int valueMS)
{
  return valueMS > -1 && ((esp_timer_get_time() - m_start) / 1000) > valueMS;
}



////////////////////////////////////////////////////////////////////////////////////////////
// isqrt

// Integer square root by Halleck's method, with Legalize's speedup
int isqrt (int x)
{
  if (x < 1)
    return 0;
  int squaredbit = 0x40000000;
  int remainder = x;
  int root = 0;
  while (squaredbit > 0) {
    if (remainder >= (squaredbit | root)) {
      remainder -= (squaredbit | root);
      root >>= 1;
      root |= squaredbit;
    } else
      root >>= 1;
    squaredbit >>= 2;
  }
  return root;
}

uint32_t msToTicks(int ms)
{
  return ms < 0 ? portMAX_DELAY : pdMS_TO_TICKS(ms);
}

} // namespace fabgl
