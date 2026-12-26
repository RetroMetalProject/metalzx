// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// emu_credits (emu_credits.h): a machine's credit section, drawn (look A) and keyed. From METALCPC's
// machine/cpc_credits.cpp and cpc_ui.cpp, shared with METALZX.
#include <stdio.h>
#include <string.h>
#include "rmlook.h"
#include "rmkeys.h"
#include "qrcodegen.h"
#include "emu_credits.h"

// ---- the screen

// On composite's 240 or 288 lines (each shown twice as tall) a square is half as high as wide
static bool HalfLines (const TRMLook &L)	{ return L.S.nHeight <= 300; }

static int Centre (const TRMLook &L, const char *pText, const TRMFont &F, int nScale)
{
	return (L.S.nWidth - RMTextWidth (pText, F) * nScale) / 2;
}

// An EBF8 picture ("EBF8", the width and height, then a byte a pixel, R2G2B2 as ESP32Lib's VGA), nScale wide
static void Logo (const TRMLook &L, const unsigned char *p, int x, int y, int nScale, int *pH)
{
	static const uint8_t Level[4] = {0x00, 0x55, 0xAA, 0xFF};
	const int w = p[4] | p[5] << 8, h = p[6] | p[7] << 8;
	const int sx = nScale, sy = HalfLines (L) ? (nScale + 1) / 2 : nScale;
	p += 8;
	for (int j = 0; j < h; j++)
	{
		for (int i = 0; i < w; i++)
		{
			const uint8_t v = p[j * w + i];
			RMFill (L.S, x + i * sx, y + j * sy, sx, sy, RMUI_RGB (Level[v & 3], Level[(v >> 2) & 3], Level[(v >> 4) & 3]));
		}
	}
	*pH = h * sy;
}

// A QR code: dark modules on a light square with a quiet border (as NETWORK's), at most nMaxH rows high; bMeasure: sizes only
static void Qr (const TRMLook &L, const char *pText, int x, int y, int nMaxH, int *pW, int *pH, bool bMeasure)
{
	static uint8_t Code[qrcodegen_BUFFER_LEN_FOR_VERSION (6)], Temp[qrcodegen_BUFFER_LEN_FOR_VERSION (6)];
	static const char *s_pMade;
	static bool s_bOK;
	if (s_pMade != pText)
	{
		s_pMade = pText;
		s_bOK = qrcodegen_encodeText (pText, Temp, Code, qrcodegen_Ecc_MEDIUM, 1, 6, qrcodegen_Mask_AUTO, true);
	}
	*pW = *pH = 0;
	if (!s_bOK) return;
	const int n = qrcodegen_getSize (Code), nQuiet = 2;
	const bool bHalf = HalfLines (L);
	int mh = nMaxH / (n + 2 * nQuiet);
	if (bHalf && mh < 1) mh = 1;
	const int mw = bHalf ? 2 * mh : mh;
	if (mw < 1) return;
	*pW = (n + 2 * nQuiet) * mw;
	*pH = (n + 2 * nQuiet) * mh;
	if (bMeasure) return;
	RMFill (L.S, x, y, *pW, *pH, RMUI_RGB (0xF0, 0xF2, 0xF4));
	for (int my = 0; my < n; my++)
	{
		for (int mx = 0; mx < n; mx++)
		{
			if (qrcodegen_getModule (Code, mx, my)) RMFill (L.S, x + (nQuiet + mx) * mw, y + (nQuiet + my) * mh, mw, mh, RMLookBack);
		}
	}
}

void EmuCreditsDraw (const TRMLook &L, int yTop, int yBottom, const TEmuCredits &C)
{
	const TRMSurface &S = L.S;
	const TRMFont &Title = *L.pTitle, &Text = *L.pText;
	const int nPad = L.nPad, nGap = HalfLines (L) ? 2 : 6;
	RMFill (S, 0, yTop, S.nWidth, yBottom - yTop, RMLookBack);
	const int nBar = Title.nHeight * 2 + nPad;
	int y = yTop + nGap * 2;
	if (C.pLogo != 0)			// the logo, about 3 times at 720p
	{
		const int nScale = HalfLines (L) ? 2 : S.nWidth >= 1920 ? 4 : 3;
		const int w = C.pLogo[4] | C.pLogo[5] << 8;
		int h;
		Logo (L, C.pLogo, (S.nWidth - w * nScale) / 2, y, nScale, &h);
		y += h + nGap * 2;
	}
	RMText (S, Centre (L, C.pAuthor, Title, 1), y, C.pAuthor, Title, RMLookHeadText, RMLookBack);
	y += Title.nHeight + nGap;
	RMText (S, Centre (L, C.pProject, Text, 1), y, C.pProject, Text, RMLookFolder, RMLookBack);
	y += Text.nHeight + nGap * 2;
	int qw, qh;
	const int nQrMax = yBottom - nBar - nGap * 3 - y - Text.nHeight - nGap;
	Qr (L, C.pUrl, 0, 0, nQrMax, &qw, &qh, true);
	Qr (L, C.pUrl, (S.nWidth - qw) / 2, y, nQrMax, &qw, &qh, false);
	y += qh + nGap;
	RMText (S, Centre (L, C.pUrlShown, Text, 1), y, C.pUrlShown, Text, RMLookCyan, RMLookBack);
	// the action as a selected row: a cyan bar across, its text dark, twice the title's size
	const int yBar = yBottom - nBar - nGap;
	RMFill (S, 0, yBar, S.nWidth, nBar, RMLookCyan);
	RMTextScaled (S, Centre (L, C.pAction, Title, 2), yBar + nPad / 2, C.pAction, Title, 2, RMLookSelText, RMLookCyan);
}

// ---- the section: every machine's outer screen, its second list drawn and keyed here

enum { SectionCredits = 1 };

class CEmuCreditsOuter : public CEmuOuter
{
public:
	CEmuCreditsOuter (const emu_outer_t *pOuter, const TEmuCredits *pCredits) : CEmuOuter (pOuter), m_pC (pCredits) {}

	bool OnCredits (void) const	{ return m_nSection == SectionCredits; }

	void DrawCredits (const TEmuUIFrame &F)
	{
		const TRMLook L = EmuOuterLook (F, *m_pOuter);
		RMFill (F.Full, 0, 0, F.Full.nWidth, F.Full.nHeight, RMLookBack);
		const int y = EmuOuterHeader (L, *m_pOuter, SectionCredits);
		const int yStatus = L.S.nHeight - L.nFoot - RMLookStatusH (L);
		EmuCreditsDraw (L, y, yStatus, *m_pC);
		RMLookStatusLine (L, "", m_bAskExit ? "ESC again: exit to the launcher" : F.pMessage != 0 ? F.pMessage : "",
				  RMLookFolder);
		const char *const Keys[] = {"ENTER", m_pC->pActionKey, "ESC", "back", "CTRL < >", "section", 0};
		RMLookFooter (L, Keys, F.pVideo);
		if (F.pKeep != 0) RMLookKeep (L, F.pKeep->pMode, F.pKeep->pOld, F.pKeep->nSeconds, F.pKeep->nTotal);
	}

	int KeyCredits (unsigned nKey, const TEmuUIFrame &F, TEmuUIAct &rAct)
	{
		if (nKey == RMKeyTab || nKey == RMKeyBackTab || nKey == RMKeyCtrlLeft || nKey == RMKeyCtrlRight)
		{
			return Key (nKey, F, rAct);			// the platform's sections
		}
		const bool bAsked = m_bAskExit;
		m_bAskExit = false;				// asked: anything but Esc again says no
		if (nKey == RMKeyEnter) return StartAlone (rAct);
		if (nKey == RMKeyEscape && F.bLaunched)		// "ESC again: exit to the launcher"
		{
			if (bAsked) return EmuUILauncher;
			m_bAskExit = true;
		}
		return EmuUINone;
	}

private:
	int StartAlone (TEmuUIAct &rAct)
	{
		FILE *f = fopen (m_pC->pAlonePath, "rb");	// made when missing
		if (f == 0 && (f = fopen (m_pC->pAlonePath, "wb")) != 0) fputs (m_pC->pAloneText, f);
		if (f != 0) fclose (f);
		return Start (m_pC->pAlonePath, rAct.Start, sizeof rAct.Start);
	}

	const TEmuCredits	*m_pC;
};

static CEmuCreditsOuter *s_pOuter;

void EmuCreditsSet (const emu_outer_t *pOuter, const TEmuCredits *pCredits)
{
	if (s_pOuter == 0) s_pOuter = new CEmuCreditsOuter (pOuter, pCredits);
}

static int Open (const char *pLast, bool bStay, char *pStart, size_t nStart)	{ return s_pOuter->Open (pLast, bStay, pStart, nStart); }
static void Draw (const TEmuUIFrame &F)
{
	if (s_pOuter->OnCredits ()) s_pOuter->DrawCredits (F);
	else s_pOuter->Draw (F);
}
static int Key (unsigned nKey, const TEmuUIFrame &F, TEmuUIAct &rAct)
{
	return s_pOuter->OnCredits () ? s_pOuter->KeyCredits (nKey, F, rAct) : s_pOuter->Key (nKey, F, rAct);
}
static void Menu (const TEmuUIFrame &F, const TEmuMenuModel &M, int *pRect)	{ s_pOuter->Menu (F, M, pRect); }
static void Progress (const TEmuUIFrame &F, const emu_progress_t &P)		{ s_pOuter->Progress (F, P); }
static void Run (const TEmuUIHost &rHost)					{ s_pOuter->Run (rHost); }
static void Controls (const TEmuUIFrame &F, int nPage)				{ s_pOuter->Controls (F, nPage); }

extern "C" const struct emu_ui emu_credits_ui = {Open, Draw, Key, Menu, Progress, Run, Controls, 0};
