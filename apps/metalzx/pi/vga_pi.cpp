// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESPectrum's VGA output on the Pi: VGA6Bit (ESP32Lib/VGA/VGA6Bit.h beside this file) keeps
// one persistent frame, which ESPectrum draws into as the VGA scanned it out on the ESP32: the border
// only when it changes, the OSD menus while the emulation stands still. The kernel's presenter puts it
// on the screen once per refresh and then calls VGA6Bit::interrupt (ESPectrum's pacing).
#include "ESP32Lib/VGA/VGA6Bit.h"

#include <stdlib.h>
#include <string.h>
#include "pi_port.h"

static uint8_t *s_pFrame;
static uint8_t **s_ppLines;
static int s_nWidth, s_nHeight;

VGA6Bit::Color **VGA6Bit::allocateFrameBuffer ()
{
	if (s_pFrame != 0 && xres == s_nWidth && yres == s_nHeight)
	{
		return (Color **) s_ppLines;
	}
	pi_video_source (0, 0, 0);			// not shown while it changes
	free (s_pFrame);
	free (s_ppLines);
	const size_t nBytes = (size_t) xres * yres;
	s_pFrame = (uint8_t *) aligned_alloc (64, (nBytes + 63) / 64 * 64);
	s_ppLines = (uint8_t **) malloc (yres * sizeof (uint8_t *));
	memset (s_pFrame, SBits, nBytes);		// black, with the idle sync levels
	for (int y = 0; y < yres; y++)
	{
		s_ppLines[y] = s_pFrame + (size_t) y * xres;
	}
	s_nWidth = xres;
	s_nHeight = yres;

	return (Color **) s_ppLines;
}

bool VGA6Bit::init (int nMode, const int *redPins, const int *greenPins, const int *bluePins, const int hsyncPin,
		    const int vsyncPin, const int clockPin)
{
	mode = nMode;
	initSyncBits ();
	setResolution (vidmodes[mode][vmodeproperties::hRes],
		       vidmodes[mode][vmodeproperties::vRes] / vidmodes[mode][vmodeproperties::vDiv]);
	pi_video_source (s_pFrame, s_nWidth, s_nHeight);

	return true;
}
