// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// rmsplash: the boot splash. See rmsplash.h.
#include "rmsplash.h"
#include "rmsplashdraw.h"

#include <circle/bcmframebuffer.h>
#include <circle/logger.h>
#include <circle/timer.h>

#include "rmvideo.h"

static const char From[] = "rmsplash";

const void *CRMSplash::s_pShown = 0;

boolean CRMSplash::IsIn (const void *pFirstPage)
{
	return s_pShown != 0 && s_pShown == pFirstPage;
}

void CRMSplash::Release (void)
{
	s_pShown = 0;
#if RASPPI >= 5
	CRMFrameBuffer::Forget ();
#endif
}

boolean CRMSplash::Show (void)
{
	const u64 nStart = CTimer::GetClockTicks64 ();
	// rmvideo takes the boot's output and the display's size here, before the first framebuffer changes what the
	// firmware answers
	if (CRMVideo::GetHDMIPort () == 1)
	{
		return FALSE;			// rmboot's notice, at the display's own size, asked before any frame
	}
	unsigned nWidth = 1280, nHeight = 720;
	unsigned nLogoW, nLogoH;
	int nRowsEach = 1;
	if (CRMVideo::IsTVFrame ())
	{
		// 4:3 in 720 x 480 or 576, whose pixels aren't square
		const boolean bPAL = CRMVideo::GetDisplayHz () == 50;
		nWidth = 720;
		nHeight = bPAL ? 576 : 480;
		nLogoH = nHeight / 2;
		nLogoW = nLogoH * 3 * nWidth / (4 * nHeight);
		nRowsEach = CRMVideo::IsTVFullLines () ? 1 : 2;
	}
	else
	{
		if (CRMVideo::GetHDMILines () >= 1080)
		{
			nWidth = 1920;
			nHeight = 1080;
		}
		nLogoW = nLogoH = nHeight / 2;
	}

	CRMFrameBuffer *pFrameBuffer = new CRMFrameBuffer (nWidth, nHeight, 32, nWidth, 2 * nHeight);
	if (   pFrameBuffer == 0 || !pFrameBuffer->Initialize ()
	    || pFrameBuffer->GetWidth () != nWidth || pFrameBuffer->GetHeight () != nHeight)
	{
		CLogger::Get ()->Write (From, LogNotice, "no frame %ux%u: no splash", nWidth, nHeight);
		delete pFrameBuffer;
		return FALSE;
	}
	const u64 nFrame = CTimer::GetClockTicks64 ();
	const TRMSurface Page = {(uint32_t *) (uintptr) pFrameBuffer->GetBuffer (), (int) nWidth, (int) nHeight,
				 (int) (pFrameBuffer->GetPitch () / 4)};
	const boolean bDrawn = RMSplashDraw (Page, (int) nLogoW, (int) nLogoH, nRowsEach);
	pFrameBuffer->SetVirtualOffset (0, 0);
	s_pShown = bDrawn ? Page.pPixels : 0;
	const u64 nEnd = CTimer::GetClockTicks64 ();
	CLogger::Get ()->Write (From, LogNotice, "%s %ux%u in %ux%u at %u ms (the frame %u ms, the logo %u ms)",
				bDrawn ? "the logo" : "not decoded:", nLogoW, nLogoH, nWidth, nHeight, (unsigned) (nEnd / 1000),
				(unsigned) ((nFrame - nStart) / 1000), (unsigned) ((nEnd - nFrame) / 1000));

	return bDrawn;
}
