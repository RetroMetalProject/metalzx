// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// rmpadicons: a pad's controls as icons, by their place. One rule: an icon is
// its whole group, outlined in a quiet ink, with what is pressed solid in the key's. Included by rmlook.cpp alone; rmlook.h has
// what the others call.
//
// Sizes, as twice 720p's pixels: 2 (720p's footers), 3, 4 (1080p, CONTROLS); 0 the TV's 11 lines, drawn
// apart, a pixel there 4/9 as wide as tall; 1 the same with every line twice (480 and 576 lines).
#ifndef RM_RMPADICONS_H
#define RM_RMPADICONS_H

#include <algorithm>
#include <math.h>
#include <string.h>
#include "rmlook.h"

enum { PadFace, PadCross, PadSystem, PadShoulder };
static int PadGroup (int i)
{
	return i <= RMPadIconWest ? PadFace : i <= RMPadIconDPad ? PadCross : i <= RMPadIconSelectStart ? PadSystem : PadShoulder;
}

static void PadIconSize (int nIcon, int nSize, int *pw, int *ph)
{
	static const int W[] = {22, 24, 28, 24}, H[] = {22, 24, 10, 17}, WT[] = {25, 25, 37, 34}, HT[] = {11, 11, 7, 11};
	const int g = PadGroup (nIcon);
	*pw = nSize >= 2 ? (W[g] * nSize + 1) / 2 : WT[g];
	*ph = nSize >= 2 ? (H[g] * nSize + 1) / 2 : HT[g] * (nSize + 1);
}

// rows of characters: '#' drawn, '.' not; solid: each row from its first '#' to its last
static void PadArt (const TRMSurface &S, int x, int y, const char *const *pRows, int nRows, int nLines, bool bSolid, uint32_t nInk)
{
	for (int j = 0; j < nRows; j++)
	{
		const char *p = pRows[j];
		const int n = (int) strlen (p);
		int a = 0, b = n;
		while (a < n && p[a] != '#') a++;
		while (b > a && p[b - 1] != '#') b--;
		if (bSolid) RMFill (S, x + a, y + j * nLines, b - a, nLines, nInk);
		else for (int i = a; i < b; i++) if (p[i] == '#') RMFill (S, x + i, y + j * nLines, 1, nLines, nInk);
	}
}

// a rounded box round (cx, cy), half sizes hx, hy, the corners' radii: the distance to its edge, inside below 0
static float PadBox (float x, float y, float cx, float cy, float hx, float hy, float rTopLeft, float rTopRight, float rBottom)
{
	x -= cx, y -= cy;
	const float r = y > 0 ? rBottom : x < 0 ? rTopLeft : rTopRight;
	const float a = (x < 0 ? -x : x) - hx + r, b = (y < 0 ? -y : y) - hy + r, c = std::max (a, 0.0f), d = std::max (b, 0.0f);
	return std::min (std::max (a, b), 0.0f) + sqrtf (c * c + d * d) - r;
}

// the face buttons: the pressed one a larger disc, its outer edge where the small ring's was
static void PadDrawFace (const TRMSurface &S, int x, int y, int nIcon, int nSize, int w, int h, uint32_t nInk, uint32_t nRing)
{
	static const char *const Ring[] = {"..###..", "##...##", "..###.."};
	static const char *const Disc[] = {"...#####...", ".#########.", "###########", ".#########.", "...#####..."};
	for (int b = RMPadIconNorth; b <= RMPadIconWest; b++)
	{
		const bool bOn = b == nIcon, bTV = nSize < 2;
		const int k = nSize + 1;
		const int dw = bTV ? (bOn ? 11 : 7) : w * (bOn ? 10 : 6) / 22, dh = bTV ? (bOn ? 5 : 3) * k : dw;
		const int bx = x + (b == RMPadIconWest ? 0 : b == RMPadIconEast ? w - dw : (w - dw) / 2);
		const int by = y + (b == RMPadIconNorth ? 0 : b == RMPadIconSouth ? h - dh : (h - dh) / 2);
		if (bTV)
		{
			PadArt (S, bx, by, bOn ? Disc : Ring, bOn ? 5 : 3, k, false, bOn ? nInk : nRing);
			continue;
		}
		const float R = (float) dw / 2 - 0.25f, r0 = R - (nSize > 2 ? 2 : 1);
		for (int j = 0; j < dw; j++)
		{
			for (int i = 0; i < dw; i++)
			{
				const float a = (float) i + 0.5f - (float) dw / 2, c = (float) j + 0.5f - (float) dw / 2, q = a * a + c * c;
				if (q <= R * R && (bOn || q > r0 * r0)) RMFill (S, bx + i, by + j, 1, 1, bOn ? nInk : nRing);
			}
		}
	}
}

// the TV's box: strokes of 2 pixels and a line, the outer top corner cut
static void PadTVBox (const TRMSurface &S, int x, int y, int w, int k, bool bOn, bool bLeft, uint32_t nInk, uint32_t nRing)
{
	const int c = bLeft ? 4 : 2, d = bLeft ? 2 : 4;
	const uint32_t n = bOn ? nInk : nRing;
	RMFill (S, x + c, y, w - c - d, k, n);
	RMFill (S, x + 2, y + 4 * k, w - 4, k, n);
	if (bOn)
	{
		RMFill (S, x, y + k, w, 3 * k, n);
		return;
	}
	RMFill (S, x, y + k, 2, 3 * k, n);
	RMFill (S, x + w - 2, y + k, 2, 3 * k, n);
}

static void PadIcon (const TRMSurface &S, int x, int y, int nIcon, int nSize, uint32_t nInk, uint32_t nRing)
{
	int w, h;
	PadIconSize (nIcon, nSize, &w, &h);
	const int g = PadGroup (nIcon), k = nSize + 1;
	const bool bAll = nIcon == RMPadIconDPad, bV = bAll || nIcon == RMPadIconUpDown, bH = bAll || nIcon == RMPadIconLeftRight;
	const bool bUp = bV || nIcon == RMPadIconUp, bDown = bV || nIcon == RMPadIconDown;
	const bool bLeft = bH || nIcon == RMPadIconLeft, bRight = bH || nIcon == RMPadIconRight;
	const bool bSelect = nIcon == RMPadIconSelect || nIcon == RMPadIconSelectStart, bHome = nIcon == RMPadIconHome;
	const bool bStart = nIcon == RMPadIconStart || nIcon == RMPadIconSelectStart;
	const bool bLB = nIcon == RMPadIconLB || nIcon == RMPadIconBumpers, bRB = nIcon == RMPadIconRB || nIcon == RMPadIconBumpers;
	const bool bLT = nIcon == RMPadIconLT || nIcon == RMPadIconTriggers, bRT = nIcon == RMPadIconRT || nIcon == RMPadIconTriggers;
	if (g == PadFace)
	{
		PadDrawFace (S, x, y, nIcon, nSize, w, h, nInk, nRing);
		return;
	}
	if (nSize < 2)
	{
		if (g == PadCross)
		{
			static const char *const Cross[] = {"..........#####..........", ".........#.....#.........", ".........#.....#.........",
				"..########.....########..", "##.....................##", "##.....................##", "##.....................##",
				"..########.....########..", ".........#.....#.........", ".........#.....#.........", "..........#####.........."};
			PadArt (S, x, y, Cross, 11, k, false, nRing);
			if (bUp) RMFill (S, x + 10, y, 5, k, nInk), RMFill (S, x + 9, y + k, 7, 2 * k, nInk);
			if (bDown) RMFill (S, x + 10, y + 10 * k, 5, k, nInk), RMFill (S, x + 9, y + 8 * k, 7, 2 * k, nInk);
			if (bLeft) RMFill (S, x + 2, y + 3 * k, 6, 5 * k, nInk), RMFill (S, x, y + 4 * k, 2, 3 * k, nInk);
			if (bRight) RMFill (S, x + 17, y + 3 * k, 6, 5 * k, nInk), RMFill (S, x + 23, y + 4 * k, 2, 3 * k, nInk);
		}
		else if (g == PadSystem)
		{
			static const char *const Select[] = {"...#####...", "##.......##", "##.......##", "##.......##", "...#####..."};
			static const char *const Home[] = {"....#####....", "..##.....##..", "##.........##", "##.........##", "##.........##",
				"..##.....##..", "....#####...."};
			static const char *const Start[] = {"##.......", "#####....", "##..###..", "##....###", "##..###..",
				"#####....", "##......."};
			PadArt (S, x, y + k, Select, 5, k, bSelect, bSelect ? nInk : nRing);
			PadArt (S, x + 13, y, Home, 7, k, bHome, bHome ? nInk : nRing);
			PadArt (S, x + 28, y, Start, 7, k, bStart, bStart ? nInk : nRing);
		}
		else
		{
			PadTVBox (S, x + 3, y, 11, k, bLT, true, nInk, nRing);
			PadTVBox (S, x + 20, y, 11, k, bRT, false, nInk, nRing);
			PadTVBox (S, x, y + 6 * k, 16, k, bLB, true, nInk, nRing);
			PadTVBox (S, x + 18, y + 6 * k, 16, k, bRB, false, nInk, nRing);
		}
		return;
	}
	if (g == PadSystem && nSize == 2)		// as drawn by hand
	{
		static const char *const Select[] = {"..####..", ".#....#.", "#......#", "#......#", "#......#", "#......#", ".#....#.", "..####.."};
		static const char *const Home[] = {"...####...", "..#....#..", ".#......#.", "#........#", "#........#", "#........#", "#........#",
			".#......#.", "..#....#..", "...####..."};
		static const char *const Start[] = {"#.......", "###.....", "#..##...", "#....##.", "#......#", "#......#", "#....##.", "#..##...",
			"###.....", "#......."};
		PadArt (S, x, y + 1, Select, 8, 1, bSelect, bSelect ? nInk : nRing);
		PadArt (S, x + 9, y, Home, 10, 1, bHome, bHome ? nInk : nRing);
		PadArt (S, x + 20, y, Start, 10, 1, bStart, bStart ? nInk : nRing);
		return;
	}
	const float s = (float) nSize / 2, t = (nSize > 2 ? 2 : 1) / s;		// t: the stroke, in 720p's pixels
	for (int j = 0; j < h; j++)
	{
		for (int i = 0; i < w; i++)
		{
			const float u = ((float) i + 0.5f) / s, v = ((float) j + 0.5f) / s;
			float d[4];
			bool on[4] = {false, false, false, false};
			int n = 1;
			if (g == PadCross)
			{
				d[0] = std::min (PadBox (u, v, 12, 12, 12, 4, 1.8f, 1.8f, 1.8f), PadBox (u, v, 12, 12, 4, 12, 1.8f, 1.8f, 1.8f));
				on[0] = (bUp && v < 8) || (bDown && v > 16) || (bLeft && u < 8) || (bRight && u > 16);
				if (!on[0] && nSize == 2 && (i == 8 || i == 15) && (j == 8 || j == 15)) continue;	// the inner corners open
			}
			else if (g == PadSystem)
			{
				const float a = u - 4, b = v - 5, c = u - 14;
				d[0] = sqrtf (a * a + b * b) - 4, on[0] = bSelect;
				d[1] = sqrtf (c * c + b * b) - 5, on[1] = bHome;
				const float e = (u - 28) * 0.530f, f = b * 0.848f;	// the triangle (20, 0) (28, 5) (20, 10), its
				d[2] = std::max (std::max (20 - u, u - 27.5f), std::max (e + f, e - f)), on[2] = bStart;	// tip a row's one pixel less
				n = 3;
			}
			else
			{
				d[0] = PadBox (u, v, 6, 4.5f, 4, 4.5f, 3.5f, 1.8f, 1.8f), on[0] = bLT;
				d[1] = PadBox (u, v, 18, 4.5f, 4, 4.5f, 1.8f, 3.5f, 1.8f), on[1] = bRT;
				d[2] = PadBox (u, v, 5.5f, 13.5f, 5.5f, 3.5f, 3, 1.8f, 1.8f), on[2] = bLB;
				d[3] = PadBox (u, v, 18.5f, 13.5f, 5.5f, 3.5f, 1.8f, 3, 1.8f), on[3] = bRB;
				n = 4;
			}
			for (int q = 0; q < n; q++)
			{
				if (d[q] <= -0.02f && (on[q] || d[q] > -t + 0.02f)) RMFill (S, x + i, y + j, 1, 1, on[q] ? nInk : nRing);
			}
		}
	}
}

#endif
