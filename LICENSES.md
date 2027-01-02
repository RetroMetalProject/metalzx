# Licences

MetalZX 0.5.2 beta, build d87e51d5. Everything here not listed below is MetalZX's own: **GPL-3.0-or-later**,
Copyright (c) 2026 David Crespo Tascón (`COPYING`).

| Path | Licence | Notes |
|---|---|---|
| `apps/metalzx/third_party/espectrum/` | GPL-3.0-or-later (`LICENSE`); its FabGL files (`components/fabgl/`) GPL-3.0-or-later (their `LICENSE`); bitluni's ESP32Lib (`src/ESP32Lib/`) CC BY-SA 4.0 (its Graphics headers compiled into ESPectrum's video and menus; its VGA driver not built); miniz (`src/miniz/`) MIT; the ROMs (`include/roms/`): Amstrad's, distributed with Amstrad's permission, Amstrad keeping the copyright, and the TK90X, Pentagon, TR-DOS and ZX81+ (Paul Farrow's, by his permission) ROMs as ESPectrum ships them | ESPectrum v1.4.15 (`2a2c335`, 2025-11-17), github.com/EremusOne/ESPectrum, by Víctor Iborra (Eremus), co-authored by David Crespo: the files MetalZX builds from, with ESPectrum's `README.md`; our changes marked `RASPMETAL` (`NOTICE`) |
| `apps/metalzx/pi/` | GPL-3.0-or-later, except `ESP32Lib/VGA/VGA.h` and `VGA6Bit.h`: their lines copied from ESPectrum's ESP32Lib (bitluni's mode table and sync bits) are CC BY-SA 4.0, the rest ours; `fabutils_pi.cpp` is FabGL's lines (Fabrizio Di Vittorio), GPL-3.0-or-later | The layer under ESPectrum on the Pi in place of the ESP32's: ESP-IDF, FreeRTOS, NVS in a file, FabGL's PS/2 keyboard fed from our keys, the VGA buffer |
| `apps/metalzx/machine/zx_logo.cpp` | GPL-3.0-or-later | ESPectrum's logo, from its `messages.h`, for the ESPECTRUM section |
| `components/rmui/fonts/` | Public domain | Made by `tools/psf2c.py` from console-setup's Terminus Bold and VGA fonts ("All console fonts are public domain by nature"), and `fixed5x7.h` by `tools/pcf2c.py` from X11's font-misc-misc ("Public domain font.  Share and enjoy."), its zero our own |
| `components/rmnetui/web/*.woff2` | Public domain | The file server's page's web fonts, made from the Terminus fonts above |
| `components/rmnetui/qrcodegen.c`, `qrcodegen.h` | MIT | Project Nayuki's QR Code generator library (github.com/nayuki/QR-Code-generator, `v1.8.0`), unchanged; its notice in each file |
| `components/rmnet/rmnet.cpp`'s `brcmf_*_le` structures | ISC (Broadcom Corporation, 2012; the notice is in the file) | The Wi-Fi chip's scan results, as Circle's `driver_circle.cpp` declares them |
| `patches/circle/` | GPL-3.0-or-later | Our changes to Circle's files (`NOTICE`) |
| `components/rmboot/art/splash.jpg` (and `build/art/rmsplashjpg.h`, made from it) | **Not under the GPL:** Copyright (c) 2026 David Crespo Tascón, all rights reserved | Retro Metal Project's logo, shown as the program starts. It travels with this program's own copies, the program and this source; a modified version uses its own |
| `components/rmboot/stb_image.h` | MIT or public domain (both texts at its end) | stb_image v2.30 (Sean Barrett, github.com/nothings/stb), unmodified; its JPEG decoder alone is compiled, for the picture above |
| `third_party/circle/` | GPL-3.0-or-later | Circle (Rene Stange), github.com/rsta2/circle; its `addon/fatfs` (FatFs by ChaN) has its own BSD-style licence, and its `boot/armstub/armstub8.S` (built into `armstub8-rpi4.bin`; Raspberry Pi (Trading) Ltd and Stephen Warren, modified for Circle) BSD-3-Clause |
| `third_party/circle/addon/wlan/` | Circle's own files GPL-3.0-or-later; the Broadcom Wi-Fi driver ported from Plan 9 (`ether4330.c` and its glue) "GNU General Public License ... version 2" (`addon/wlan/Plan9License`, UC Berkeley's release of Plan 9) | Circle's Wi-Fi add-on, distributed as part of Circle |
| `third_party/circle-stdlib/` | GPL-3.0 | circle-stdlib (Stephan Mühlstrasser), github.com/smuehlst/circle-stdlib |
| `third_party/circle-newlib/` | Its files' own, mostly BSD-style (`COPYING.NEWLIB`) | newlib for Circle, github.com/smuehlst/circle-newlib |
| `third_party/hostap/` | BSD (its `COPYING`) | hostap's WPA supplicant for Circle (github.com/rsta2/hostap), for Wi-Fi |

The commits of the four third-party repositories are in `third_party.txt`; each is an unmodified fork in the
RetroMetalProject organisation.
