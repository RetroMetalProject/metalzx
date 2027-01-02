// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The boot splash's drawing, apart from Circle so the PC draws the same: the logo (art/splash.jpg, 540 x 540) centred on
// black at the size given.
#ifndef RM_RMSPLASHDRAW_H
#define RM_RMSPLASHDRAW_H

#include "rmui.h"

// nWidth x nHeight: the logo's size in the surface's pixels, each at most the picture's 540 (it is only scaled down).
// nRowsEach: 2 on composite's progressive scan, which shows every other row: each of the logo's rows drawn twice; else 1.
// FALSE: the picture couldn't be decoded (no memory), the surface black
bool RMSplashDraw (const TRMSurface &S, int nWidth, int nHeight, int nRowsEach);

#endif
