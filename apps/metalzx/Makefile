# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 David Crespo Tascón
#
# metalzx (METALZX): build with `tools/rpi build metalzx`.
# A standard-library kernel on components/emu_platform: ESPectrum v1.4.15 (third_party/espectrum, a copy
# with our changes marked RASPMETAL) over the Pi layer in pi/ (ESP-IDF, FreeRTOS, NVS, fabgl's PS/2 controller, ESP32Lib's VGA,
# pwm_audio), its loop on a stack of its own (machine/cothread.*), the glue in machine/zx.cpp; GAMES and the ESPECTRUM section
# through emu_platform's emu_credits.

COMPONENTS = rmlink rmfiles rmsettings rmapps rmui rmlook rmbrowse rminput rminputui rmvideo rmsound rmnet rmnetui emu_platform filecmd rmboot

include ../../mk/circle-stdlib.mk

ZX	= third_party/espectrum
FABGL	= $(ZX)/components/fabgl/src
# ESPectrum's sources as the ESP32-P4 version builds them: all of src/ but main (pi/zx_pi.cpp), the ZX keyboard and the audio input
# (pi/zxkeyb_pi.cpp, pi/audioin_pi.cpp); fabgl's keyboard and mouse only. $(sort): wildcard's order is the locale's collation,
# which moves objects in the link (CPU.o and CaptureBMP.o on GitHub's C locale), so the release's kernels differ
ZXSRCS	= $(filter-out $(ZX)/src/main.cpp $(ZX)/src/ZXKeyb.cpp $(ZX)/src/AudioIn.cpp,$(sort $(wildcard $(ZX)/src/*.cpp))) \
	  $(ZX)/src/disk/wd1793.cpp \
	  $(FABGL)/devdrivers/keyboard.cpp $(FABGL)/devdrivers/kbdlayouts.cpp $(FABGL)/devdrivers/kbjoystick.cpp \
	  $(FABGL)/devdrivers/mouse.cpp $(FABGL)/comdrivers/ps2device.cpp $(FABGL)/codepages.cpp
ZXOBJS	= $(ZXSRCS:.cpp=.o) $(ZX)/src/miniz/miniz.o
PIOBJS	= pi/zx_pi.o pi/vga_pi.o pi/ps2controller_pi.o pi/fabutils_pi.o pi/pwm_audio_pi.o pi/freertos_pi.o pi/espidf_pi.o \
	  pi/nvs_pi.o pi/dirent_pi.o pi/joy_pi.o pi/zxkeyb_pi.o pi/audioin_pi.o
MACHOBJS = machine/zx.o machine/zx_outer.o machine/zx_logo.o machine/cothread.o machine/cothread_switch.o
EMUOBJS	= emu_kernel.o emu_screens.o emu_states.o emu_outer.o emu_card.o emu_files.o emu_credits.o

OBJS	= main.o $(MACHOBJS) $(PIOBJS) $(ZXOBJS) \
	  $(EMUOBJS) rmfan.o rmsplash.o rmsplashdraw.o rmui.o rmlink.o rmsettings.o rmclock.o rmnet.o udpconnection.o rmnetui.o rmnetui_pi.o rmfileserver.o qrcodegen.o rmfiles.o rmapps.o rminput.o rmpadmap.o rmvideo.o \
	  rmsound.o usbdevicefactory.o usbgamepadxboxone.o \
	  rminputui.o rminputui_pi.o rmlook.o rmlookvideo.o rmbrowse.o rmimage.o rmimagedevice.o fm.o fmscreen.o fmkeys.o fmhost.o

# Two worlds of ESP32 headers: emu_platform's stand-ins (components/emu_platform/compat) for the platform and the glue,
# the Pi layer's (pi/include; pi/ first, for its ESP32Lib/VGA and pwm_audio.h) for ESPectrum and the layer itself; neither on
# the global path, which Circle puts first
COMPAT	 = -I$(RASPMETAL)/components/emu_platform/compat
ZXFLAGS	 = -I$(CURDIR)/pi -I$(CURDIR)/pi/include -I$(CURDIR)/$(ZX)/include -I$(CURDIR)/$(ZX)/src \
	   -I$(CURDIR)/$(FABGL) -I$(CURDIR)/$(FABGL)/comdrivers -I$(CURDIR)/$(FABGL)/devdrivers
COMPATOBJS = $(EMUOBJS) machine/zx.o machine/zx_outer.o main.o
$(COMPATOBJS) $(COMPATOBJS:.o=.d): CPPFLAGS += $(COMPAT)
machine/zx_outer.o machine/zx_outer.d: CFLAGS += $(COMPAT)
# RASPMETAL: our changes in ESPectrum's files. ESPECTRUM_PSRAM: its PSRAM build (memory is plenty). FABGL_EMULATED: fabgl's
# switch for builds off the ESP32 (no Xtensa asm, no FRC1 timer)
$(ZXOBJS) $(PIOBJS) $(ZXOBJS:.o=.d) $(PIOBJS:.o=.d): CPPFLAGS += $(ZXFLAGS) -DESPECTRUM_PSRAM -DFABGL_EMULATED
# ESPectrum builds with -w (its platformio.ini); the same here for the code that is not ours
# -funsigned-char: char as on the ESP32 (Circle builds with -fsigned-char: "V\xA1ctor" printed a space, its 0xA1 below zero)
$(ZXOBJS) $(ZXOBJS:.o=.d): CPPFLAGS += -w -funsigned-char -include pi/espectrum_pi.h
$(ZX)/src/miniz/miniz.o $(ZX)/src/miniz/miniz.d: CFLAGS += -w -funsigned-char $(ZXFLAGS)
machine/zx.o machine/zx.d: CPPFLAGS += -I$(CURDIR)/pi
# ESPectrum's logo from its messages.h, which wants fabgl (machine/zx_logo.cpp): built as ESPectrum's own
machine/zx_logo.o machine/zx_logo.d: CPPFLAGS += $(ZXFLAGS) -DESPECTRUM_PSRAM -DFABGL_EMULATED -w -funsigned-char -include pi/espectrum_pi.h
DEFINE	+= -DRASPMETAL

C_STANDARD = -std=gnu17

# rmnet and NETWORK, as the other emulators
DEFINE	+= -DEMU_RMNET
EXTRALIBS = $(CIRCLEHOME)/addon/wlan/hostap/wpa_supplicant/libwpa_supplicant.a $(CIRCLEHOME)/addon/wlan/libwlan.a \
	    $(CIRCLEHOME)/lib/sound/libsound.a

EXTRACLEAN = machine/*.o machine/*.d pi/*.o pi/*.d $(ZX)/src/*.o $(ZX)/src/*.d $(ZX)/src/disk/*.o $(ZX)/src/disk/*.d \
	     $(ZX)/src/miniz/*.o $(ZX)/src/miniz/*.d $(FABGL)/*.o $(FABGL)/*.d $(FABGL)/*/*.o $(FABGL)/*/*.d

include $(CIRCLEHOME)/Rules.mk
include ../../mk/circle-stdlib-end.mk
-include $(DEPS)
