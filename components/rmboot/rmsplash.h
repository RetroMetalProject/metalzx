// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// rmsplash: the boot splash: the RMP logo, half the screen's height, on black, from the card's
// mount until the app's own first frame, which comes only after USB and the boot keys (rmboot), about 5 s after the reset.
//
// Show, in Run or Initialize, once the card and its settings are up (they choose the output) and before USB. It asks for
// the framebuffer most apps ask for next (the display's size, 32 bits, two pages) and never frees it: the app's own
// takes its place. Nothing is shown, and the app goes on as without it, where a frame isn't possible (a Pi 4 with no display:
// rmboot's auto rule then restarts into composite) or is another's (a Pi 4's display on HDMI1: rmboot's notice).
#ifndef RM_RMSPLASH_H
#define RM_RMSPLASH_H

#include <circle/types.h>

class CRMSplash
{
public:
	static boolean Show (void);		// FALSE: not shown

	// TRUE: the app's own framebuffer, just initialized, is the splash's memory with the logo in its first page (the
	// firmware keeps the buffer when the same one is asked for again): the app may leave that page until it has drawn its
	// own in the second. Otherwise the app clears both, as without a splash
	static boolean IsIn (const void *pFirstPage);

	// before frames that aren't CRMFrameBuffer's: the Pi 5's display back as it was before the splash (nothing elsewhere)
	static void Release (void);

private:
	static const void *s_pShown;
};

#endif
