/*
	The Pi's replacement for bitluni's ESP32Lib VGA6Bit.h, found before ESPectrum's own
	through the include order. The same members and pixel format, so ESPectrum's video and OSD code is
	unchanged: a byte a pixel, R2G2B2 in bits 0-5, the idle sync levels in bits 6-7 (SBits), pixel x of
	a line at byte x ^ 2. One persistent frame, which the kernel's presenter puts on the screen at each
	refresh (pi/vga_pi.cpp, kernel.cpp).

	initSyncBits() is the original's logic: bitluni 2019, Creative Commons Attribution ShareAlike 4.0
	(https://github.com/bitluni). The rest: RaspMetal, MIT.
*/
#pragma once
#include "VGA.h"
#include "ESP32Lib/Graphics/GraphicsR2G2B2S2Swapped.h"

class VGA6Bit : public VGA, public GraphicsR2G2B2S2Swapped
{
  public:

	bool VGA6Bit_useinterrupt = false;	// no effect: interrupt() runs once per refresh anyway

	// The pins are ignored: takes the geometry of vidmodes[mode] and hands the frame to the presenter
	bool init(int mode, const int *redPins, const int *greenPins, const int *bluePins, const int hsyncPin,
		  const int vsyncPin, const int clockPin = -1);

	// ESPectrum's frame pacing (defined in its Video.cpp): sets ESPectrum::vsync. The presenter calls
	// it once per refresh, after taking the frame
	static void interrupt(void *arg);

	virtual void initSyncBits() {
		hsyncBitI = vidmodes[mode][vmodeproperties::hSyncPolarity] ? 0x40 : 0;
		vsyncBitI = vidmodes[mode][vmodeproperties::vSyncPolarity] ? 0x80 : 0;
		hsyncBit = hsyncBitI ^ 0x40;
		vsyncBit = vsyncBitI ^ 0x80;
		SBits = hsyncBitI | vsyncBitI;
	}

	virtual Color **allocateFrameBuffer();
};
