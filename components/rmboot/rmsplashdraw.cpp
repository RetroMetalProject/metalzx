// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The boot splash's drawing. See rmsplashdraw.h.
#include "rmsplashdraw.h"

#include <stdlib.h>

#include "rmsplashjpg.h"		// art/splash.jpg, made at build time (mk/circle-stdlib-end.mk)

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_image.h"
#pragma GCC diagnostic pop

// The source pixels a destination pixel covers, each with its share (of 256): an area average, as the scale is down only
struct TSpan
{
	int nFirst, nCount;
	unsigned Weight[8];
};

static void Cover (TSpan *pSpan, int nAt, int nTo, int nFrom)
{
	const int nStart = (int) ((long long) nAt * nFrom * 256 / nTo);		// in 256ths of a source pixel
	const int nEnd = (int) ((long long) (nAt + 1) * nFrom * 256 / nTo);
	pSpan->nFirst = nStart >> 8;
	pSpan->nCount = 0;
	for (int i = pSpan->nFirst; i < nFrom && i * 256 < nEnd && pSpan->nCount < 8; i++)
	{
		const int a = i * 256 > nStart ? i * 256 : nStart;
		const int b = (i + 1) * 256 < nEnd ? (i + 1) * 256 : nEnd;
		pSpan->Weight[pSpan->nCount++] = (unsigned) (b - a);
	}
}

bool RMSplashDraw (const TRMSurface &S, int nWidth, int nHeight, int nRowsEach)
{
	RMFill (S, 0, 0, S.nWidth, S.nHeight, RMUI_RGB (0, 0, 0));

	int nW, nH, nChannels;
	stbi_uc *pPicture = stbi_load_from_memory (rmsplashjpg, (int) sizeof rmsplashjpg, &nW, &nH, &nChannels, 4);
	if (pPicture == 0)
	{
		return false;
	}
	const int nRows = nHeight / nRowsEach;
	TSpan *pColumns = (TSpan *) malloc (nWidth * sizeof (TSpan));
	const bool bOK =    pColumns != 0 && nWidth <= nW && nRows <= nH && nWidth * 7 >= nW && nRows * 7 >= nH
			 && nWidth <= S.nWidth && nHeight <= S.nHeight;
	if (bOK)
	{
		for (int x = 0; x < nWidth; x++)
		{
			Cover (&pColumns[x], x, nWidth, nW);
		}
		const int x0 = (S.nWidth - nWidth) / 2;
		const int y0 = (S.nHeight - nHeight) / 2 / nRowsEach * nRowsEach;	// a row's pair on a pair of lines
		for (int y = 0; y < nRows; y++)
		{
			TSpan Row;
			Cover (&Row, y, nRows, nH);
			for (int x = 0; x < nWidth; x++)
			{
				const TSpan &Column = pColumns[x];
				unsigned r = 0, g = 0, b = 0, nSum = 0;
				for (int j = 0; j < Row.nCount; j++)
				{
					const stbi_uc *p = pPicture + ((Row.nFirst + j) * nW + Column.nFirst) * 4;
					for (int i = 0; i < Column.nCount; i++, p += 4)
					{
						const unsigned w = Row.Weight[j] * Column.Weight[i] >> 4;	// fits 32 bits
						r += p[0] * w;
						g += p[1] * w;
						b += p[2] * w;
						nSum += w;
					}
				}
				const uint32_t nColour = RMUI_RGB (r / nSum, g / nSum, b / nSum);
				for (int k = 0; k < nRowsEach; k++)
				{
					S.pPixels[(y0 + y * nRowsEach + k) * S.nPitch + x0 + x] = nColour;
				}
			}
		}
	}
	free (pColumns);
	stbi_image_free (pPicture);

	return bOK;
}
