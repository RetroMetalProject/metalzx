// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// emu_states: see emu_states.h.
#include "emu_states.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "emu_platform.h"

static const char MAGIC[] = "RMPSAVE1";
static const uint64_t NoTime = ~(uint64_t) 0;

// ---- the machine's state, in and out of the file open now
static FILE *s_pFile;
static size_t s_nLeft, s_nDone;
static bool s_bBad;

// A file with a large buffer: newlib reads through its own, 1 KB at a time without it (a PlayStation's 4.4 MB: a second). One such
// file open at a time
static FILE *Open (const std::string &rPath, const char *pMode)
{
	static char s_Buffer[256 * 1024] __attribute__ ((aligned (64)));
	FILE *pFile = fopen (rPath.c_str (), pMode);
	if (pFile != 0) setvbuf (pFile, s_Buffer, _IOFBF, sizeof s_Buffer);
	return pFile;
}

bool EmuStateOut (const void *pData, size_t nBytes)
{
	if (s_pFile == 0 || s_bBad || fwrite (pData, 1, nBytes, s_pFile) != nBytes)
	{
		s_bBad = true;
		return false;
	}
	s_nDone += nBytes;
	return true;
}

bool EmuStateIn (void *pData, size_t nBytes)
{
	if (s_pFile == 0 || s_bBad || nBytes > s_nLeft || fread (pData, 1, nBytes, s_pFile) != nBytes)
	{
		s_bBad = true;
		return false;
	}
	s_nLeft -= nBytes;
	return true;
}

// ---- pictures
// A picture of sw x sh pixels (rGet (x, y): 0xRRGGBB) drawn w x h, each pixel the area-weighted mix of those it covers
template<class TGet, class TPut> static void Resample (int sw, int sh, int w, int h, TGet Get, TPut Put)
{
	for (int y = 0; y < h; y++)
	{
		const int y0 = (int) ((int64_t) y * sh * 256 / h), y1 = std::max (y0 + 1, (int) ((int64_t) (y + 1) * sh * 256 / h));
		for (int x = 0; x < w; x++)
		{
			const int x0 = (int) ((int64_t) x * sw * 256 / w), x1 = std::max (x0 + 1, (int) ((int64_t) (x + 1) * sw * 256 / w));
			uint64_t R = 0, G = 0, B = 0, n = 0;
			for (int v = y0 >> 8; v <= (y1 - 1) >> 8; v++)
			{
				const int wy = std::min (y1, (v + 1) << 8) - std::max (y0, v << 8);
				for (int u = x0 >> 8; u <= (x1 - 1) >> 8; u++)
				{
					const unsigned k = (unsigned) (wy * (std::min (x1, (u + 1) << 8) - std::max (x0, u << 8)));
					const uint32_t c = Get (u, v);
					R += (uint64_t) ((c >> 16) & 255) * k;
					G += (uint64_t) ((c >> 8) & 255) * k;
					B += (uint64_t) (c & 255) * k;
					n += k;
				}
			}
			Put (x, y, (uint32_t) (R / n) << 16 | (uint32_t) (G / n) << 8 | (uint32_t) (B / n));
		}
	}
}

static inline uint16_t To565 (uint32_t c)	{ return (uint16_t) ((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F)); }
static inline uint32_t From565 (uint16_t c)
{
	const uint32_t r = c >> 11, g = c >> 5 & 63, b = c & 31;
	return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

void CEmuStates::Take (const TEmuGame &G, bool b43)
{
	m_Thumb.assign (EMU_THUMB_W * EMU_THUMB_H, 0);
	// the picture's shape: the TV's, or its pixels' (square if the machine says none), within the thumbnail's 4:3
	int w = EMU_THUMB_W, h = EMU_THUMB_H;
	if (!b43)
	{
		const int nNum = G.nShapeNum > 0 ? G.nShapeNum : 1, nDen = G.nShapeDen > 0 ? G.nShapeDen : 1;
		const int a = (G.bHalfPixels ? G.nWidth / 2 : G.nWidth) * nNum, b = G.nHeight * nDen;	// a : b
		if (a * h > w * b) h = w * b / a; else w = h * a / b;
	}
	const int ox = (EMU_THUMB_W - w) / 2, oy = (EMU_THUMB_H - h) / 2;
	uint16_t *const pOut = m_Thumb.data ();
	auto Put = [=] (int x, int y, uint32_t c) { pOut[(y + oy) * EMU_THUMB_W + x + ox] = To565 (c); };
	if (G.bRGB) Resample (G.nWidth, G.nHeight, w, h, [&] (int x, int y) { return ((const uint32_t *) (G.pPixels + y * G.nPitch))[x]; }, Put);
	else Resample (G.nWidth, G.nHeight, w, h, [&] (int x, int y) { return G.pLut[G.pPixels[y * G.nPitch + x]]; }, Put);
	for (TPicture &r : m_Pictures) if (r.Path == "now") r.Path.clear ();
}

// ---- the files
void CEmuStates::Open (const TRMBrowseCard &rCard, const std::string &rDir, const std::string &rName, const std::string &rExt, const char *pId,
		       const char *pVersion, const char *pOldExt, uint32_t nGameBytes, uint32_t nGameCrc)
{
	m_Card = rCard;
	m_Dir = rDir;
	m_File = rName + rExt;
	m_OldBase = rName;
	m_OldExt = pOldExt;
	m_Id = pId;
	m_Version = pVersion != 0 ? pVersion : "";
	m_nGameBytes = nGameBytes;
	m_nGameCrc = nGameCrc;
	nSel = m_nTop = 0;
	bAskDelete = false;
	Say.clear ();
	for (TPicture &r : m_Pictures) r.Path.clear ();
	List ();
}

std::string CEmuStates::File (const char *pWhat) const
{
	return RMBrowseJoin (RMBrowseJoin (m_Dir, EMU_STATES_DIR), m_File + "." + m_Id + "-" + pWhat + ".rms");
}

std::string CEmuStates::Tmp (void) const	{ return RMBrowseJoin (RMBrowseJoin (m_Dir, EMU_STATES_DIR), "saving.tmp"); }

void CEmuStates::List (void)
{
	std::vector<TEmuStateItem> Were;
	Were.swap (m_Items);
	m_Items.push_back ({EmuStateNew, "", 0, "", true, 0, {}, ""});
	std::vector<TRMBrowseEntry> All;
	const std::string Folder = RMBrowseJoin (m_Dir, EMU_STATES_DIR), Start = m_File + "." + m_Id + "-";
	if (m_Card.List != 0 && m_Card.List (Folder, All))
	{
		for (const TRMBrowseEntry &rE : All)
		{
			const std::string &N = rE.Name;
			if (   rE.bDir || N.size () <= Start.size () + 4 || strncasecmp (N.c_str (), Start.c_str (), Start.size ()) != 0
			    || strcasecmp (N.c_str () + N.size () - 4, ".rms") != 0) continue;
			const std::string What = N.substr (Start.size (), N.size () - 4 - Start.size ());
			TEmuStateItem I = {EmuStateSaved, RMBrowseJoin (Folder, N), 0, "", false, NoTime, {}, ""};
			char *pEnd = 0;
			if (strcasecmp (What.c_str (), "undo") == 0) I.Kind = EmuStateUndo;
			else if (What.size () > 4 && strncasecmp (What.c_str (), "slot", 4) == 0) I.Kind = EmuStateMigrated, I.Slot = What.substr (4);
			else if ((I.nNumber = (unsigned) strtoul (What.c_str (), &pEnd, 10)) == 0 || *pEnd != '\0') continue;
			for (const TEmuStateItem &r : Were) if (r.Path == I.Path && r.bRead) I = r;	// known already
			m_Items.push_back (I);
		}
	}
	// SAVE STATE, UNDO LOAD, the newest first, then the migrated ones by their slot
	std::stable_sort (m_Items.begin () + 1, m_Items.end (), [] (const TEmuStateItem &a, const TEmuStateItem &b)
		{ return a.Kind != b.Kind ? a.Kind < b.Kind : a.Kind == EmuStateSaved ? a.nNumber > b.nNumber : strcasecmp (a.Slot.c_str (), b.Slot.c_str ()) < 0; });
	m_Old.clear ();
	All.clear ();
	if (m_Card.List != 0 && m_Card.List (m_Dir, All))
	{
		for (const TRMBrowseEntry &rE : All)
		{
			const std::string &N = rE.Name;
			if (rE.bDir || N.size () != m_OldBase.size () + m_OldExt.size () + 1 || strncasecmp (N.c_str (), m_OldBase.c_str (), m_OldBase.size ()) != 0
			    || strncasecmp (N.c_str () + m_OldBase.size (), m_OldExt.c_str (), m_OldExt.size ()) != 0) continue;
			const char c = N.back () >= 'a' && N.back () <= 'z' ? N.back () - 'a' + 'A' : N.back ();
			if ((c >= '1' && c <= '9') || (c >= 'A' && c <= 'Z')) m_Old.push_back (std::string (1, c));
		}
		std::sort (m_Old.begin (), m_Old.end ());
	}
	nSel = std::min (nSel, (int) m_Items.size () - 1);
}

int CEmuStates::Find (const char *pWhat) const
{
	for (size_t i = 1; i < m_Items.size (); i++)
	{
		const TEmuStateItem &r = m_Items[i];
		if (r.Kind == EmuStateUndo ? strcasecmp (pWhat, "undo") == 0 : r.Kind == EmuStateSaved ? (unsigned) atoi (pWhat) == r.nNumber
					   : strcasecmp (pWhat, ("slot" + r.Slot).c_str ()) == 0) return (int) i;
	}
	return -1;
}

TEmuStateHeader CEmuStates::Header (void) const
{
	TEmuStateHeader H;
	memset (&H, 0, sizeof H);
	memcpy (H.Magic, MAGIC, 8);
	H.nPlayedUs = NoTime;
	H.nGameBytes = m_nGameBytes;
	H.nGameCrc = m_nGameCrc;
	snprintf (H.Machine, sizeof H.Machine, "%s", m_Id.c_str ());
	snprintf (H.Version, sizeof H.Version, "%s", m_Version.c_str ());
	snprintf (H.Game, sizeof H.Game, "%s", m_File.c_str ());
	return H;
}

bool CEmuStates::Write (const std::string &rPath, const TEmuStateMachine &rMachine, unsigned nNumber, uint64_t nPlayedUs, const TEmuStateTime &rTime)
{
	mkdir (m_Card.Host (RMBrowseJoin (m_Dir, EMU_STATES_DIR)).c_str (), 0777);	// refused when there
	const std::string Path = m_Card.Host (rPath);
	TEmuStateHeader H = Header ();
	const bool bThumb = m_Thumb.size () == EMU_THUMB_W * EMU_THUMB_H;
	const size_t nThumb = bThumb ? m_Thumb.size () * 2 : 0;
	H.nThumbAt = bThumb ? sizeof H : 0;
	H.nThumbW = EMU_THUMB_W;
	H.nThumbH = EMU_THUMB_H;
	H.nStateAt = (uint32_t) (sizeof H + nThumb);
	H.nNumber = nNumber;
	H.nPlayedUs = nPlayedUs;
	H.Time = rTime;
	FILE *pFile = ::Open (Path, "wb");
	if (pFile == 0) return false;
	bool bOK = fwrite (&H, sizeof H, 1, pFile) == 1 && (!bThumb || fwrite (m_Thumb.data (), nThumb, 1, pFile) == 1);
	if (bOK)
	{
		s_pFile = pFile;
		s_nDone = 0;
		s_bBad = false;
		bOK = rMachine.Write () && !s_bBad && s_nDone != 0;
		s_pFile = 0;
		H.nStateBytes = (uint32_t) s_nDone;
		bOK = bOK && fseek (pFile, 0, SEEK_SET) == 0 && fwrite (&H, sizeof H, 1, pFile) == 1;
	}
	bOK = fclose (pFile) == 0 && bOK;
	if (!bOK) remove (Path.c_str ());
	return bOK;
}

bool CEmuStates::ReadHeader (FILE *pFile, TEmuStateHeader *pHeader)
{
	return    fread (pHeader, sizeof *pHeader, 1, pFile) == 1 && memcmp (pHeader->Magic, MAGIC, 8) == 0 && pHeader->nStateBytes != 0
	       && fseek (pFile, 0, SEEK_END) == 0 && ftell (pFile) >= (long) pHeader->nStateAt + (long) pHeader->nStateBytes;
}

bool CEmuStates::ReadState (const std::string &rPath, const TEmuStateMachine &rMachine, TEmuStateHeader *pHeader, bool *pBad)
{
	FILE *pFile = ::Open (m_Card.Host (rPath), "rb");
	*pBad = pFile == 0 || !ReadHeader (pFile, pHeader) || fseek (pFile, (long) pHeader->nStateAt, SEEK_SET) != 0;
	bool bOK = !*pBad;
	if (bOK)
	{
		s_pFile = pFile;
		s_nLeft = pHeader->nStateBytes;
		s_bBad = false;
		bOK = rMachine.Read (pHeader->nStateBytes) && !s_bBad;
		s_pFile = 0;
	}
	if (pFile != 0) fclose (pFile);
	return bOK;
}

TEmuStateResult CEmuStates::Save (const TEmuStateMachine &rMachine, uint64_t nPlayedUs, const TEmuStateTime &rTime)
{
	List ();
	unsigned nNumber = 1;
	for (const TEmuStateItem &r : m_Items) if (r.Kind == EmuStateSaved) nNumber = std::max (nNumber, r.nNumber + 1);
	char Number[16];
	snprintf (Number, sizeof Number, "%03u", nNumber);
	if (!Write (Tmp (), rMachine, nNumber, nPlayedUs, rTime)) return EmuStateNoRoom;
	if (rename (m_Card.Host (Tmp ()).c_str (), m_Card.Host (File (Number)).c_str ()) != 0)
	{
		remove (m_Card.Host (Tmp ()).c_str ());
		return EmuStateNoRoom;
	}
	// the game goes on from here: the load is no longer to be undone
	const std::string Undo = File ("undo");
	remove (m_Card.Host (Undo).c_str ());
	for (TPicture &r : m_Pictures) if (strcasecmp (r.Path.c_str (), Undo.c_str ()) == 0) r.Path.clear ();
	List ();
	return EmuStateOK;
}

TEmuStateResult CEmuStates::Load (int nItem, const TEmuStateMachine &rMachine, uint64_t *pPlayedUs, const TEmuStateTime &rTime)
{
	if (nItem < 1 || nItem >= (int) m_Items.size ()) return EmuStateBad;
	const std::string Path = m_Items[nItem].Path, Undo = File ("undo");
	// the file known good before anything is written
	TEmuStateHeader H;
	FILE *pFile = fopen (m_Card.Host (Path).c_str (), "rb");
	const bool bGood = pFile != 0 && ReadHeader (pFile, &H);
	if (pFile != 0) fclose (pFile);
	if (!bGood) return EmuStateBad;
	// the game running kept first; it takes UNDO LOAD's name only once the other is in. Loading UNDO LOAD itself keeps nothing:
	// it only goes back, and stays; another version's, which the core may refuse halfway, still has it put by
	const bool bUndo = m_Items[nItem].Kind == EmuStateUndo;
	H.Version[sizeof H.Version - 1] = '\0';
	const bool bKeep = !bUndo || m_Version != H.Version;
	if (bKeep && !Write (Tmp (), rMachine, 0, *pPlayedUs, rTime)) return EmuStateNoUndo;
	bool bBad;
	if (!ReadState (Path, rMachine, &H, &bBad))
	{
		if (bKeep)				// a core may have begun on it: the game running put back
		{
			TEmuStateHeader Back;
			bool bLost;
			ReadState (Tmp (), rMachine, &Back, &bLost);
			remove (m_Card.Host (Tmp ()).c_str ());
		}
		return bBad ? EmuStateBad : EmuStateOther;
	}
	if (H.nPlayedUs != NoTime) *pPlayedUs = H.nPlayedUs;
	if (bUndo)
	{
		if (bKeep) remove (m_Card.Host (Tmp ()).c_str ());
		return EmuStateOK;
	}
	remove (m_Card.Host (Undo).c_str ());
	rename (m_Card.Host (Tmp ()).c_str (), m_Card.Host (Undo).c_str ());
	for (TPicture &r : m_Pictures) if (strcasecmp (r.Path.c_str (), Undo.c_str ()) == 0) r.Path.clear ();
	for (TEmuStateItem &r : m_Items) if (r.Kind == EmuStateUndo) r.bRead = false;		// another file now: read again
	List ();
	return EmuStateOK;
}

bool CEmuStates::Delete (int nItem)
{
	if (nItem < 1 || nItem >= (int) m_Items.size ()) return false;
	const std::string Path = m_Items[nItem].Path;
	const bool bOK = remove (m_Card.Host (Path).c_str ()) == 0;
	for (TPicture &r : m_Pictures) if (r.Path == Path) r.Path.clear ();
	List ();
	return bOK;
}

int CEmuStates::Migrate (void (*pProgress) (int, int, const char *, void *), void *pContext)
{
	const std::vector<std::string> Old = m_Old;
	static uint8_t s_Buffer[65536];
	int nMade = 0;
	mkdir (m_Card.Host (RMBrowseJoin (m_Dir, EMU_STATES_DIR)).c_str (), 0777);
	for (size_t i = 0; i < Old.size (); i++)
	{
		if (pProgress != 0) pProgress ((int) i + 1, (int) Old.size (), Old[i].c_str (), pContext);
		const std::string From = m_Card.Host (RMBrowseJoin (m_Dir, m_OldBase + m_OldExt + Old[i])), To = m_Card.Host (Tmp ());
		std::string Name = File (("slot" + Old[i]).c_str ());
		for (int n = 2; n < 100; n++)		// made before, and an old one saved since: the next free name
		{
			FILE *pThere = fopen (m_Card.Host (Name).c_str (), "rb");
			if (pThere == 0) break;
			fclose (pThere);
			Name = File (("slot" + Old[i] + "-" + std::to_string (n)).c_str ());
		}
		TEmuStateHeader H = Header ();
		H.Version[0] = '\0';			// which version's isn't known
		H.nStateAt = sizeof H;
		FILE *pFrom = fopen (From.c_str (), "rb"), *pTo = pFrom != 0 ? fopen (To.c_str (), "wb") : 0;
		bool bOK = pTo != 0 && fwrite (&H, sizeof H, 1, pTo) == 1;
		uint32_t nCrc = 0, nBack = 0;
		size_t n;
		while (bOK && (n = fread (s_Buffer, 1, sizeof s_Buffer, pFrom)) > 0)
		{
			nCrc = emu_crc32 (nCrc, s_Buffer, n);
			bOK = fwrite (s_Buffer, 1, n, pTo) == n;
			H.nStateBytes += (uint32_t) n;
		}
		bOK = bOK && H.nStateBytes != 0 && !ferror (pFrom) && fseek (pTo, 0, SEEK_SET) == 0 && fwrite (&H, sizeof H, 1, pTo) == 1;
		if (pFrom != 0) fclose (pFrom);
		if (pTo != 0) bOK = fclose (pTo) == 0 && bOK;
		TEmuStateHeader Check;			// read back from the card before the old one goes
		FILE *pBack = bOK ? fopen (To.c_str (), "rb") : 0;
		bOK = pBack != 0 && ReadHeader (pBack, &Check) && Check.nStateBytes == H.nStateBytes && fseek (pBack, sizeof H, SEEK_SET) == 0;
		while (bOK && (n = fread (s_Buffer, 1, sizeof s_Buffer, pBack)) > 0) nBack = emu_crc32 (nBack, s_Buffer, n);
		if (pBack != 0) fclose (pBack);
		if (!bOK || nBack != nCrc || rename (To.c_str (), m_Card.Host (Name).c_str ()) != 0)
		{
			remove (To.c_str ());
			continue;
		}
		remove (From.c_str ());
		nMade++;
	}
	List ();
	return nMade;
}

// ---- the screen
static int C (const TRMLook &L, int nTV, int nHDMI)	{ return L.bComposite ? nTV * (L.Full.nHeight >= 480 ? 2 : 1) : L.S.nWidth >= 1920 ? nHDMI * 3 / 2 : nHDMI; }

CEmuStates::TLayout CEmuStates::Layout (const TRMLook &L)
{
	const TRMSurface &S = L.S;
	const int T = L.pText->nHeight;
	TLayout Y;
	Y.nCols = L.bComposite ? 3 : 4;
	Y.nRows = 2;
	Y.g = C (L, 2, 5);
	Y.cap = T + C (L, 2, 8);
	Y.x0 = L.nPad;
	Y.y0 = L.nHead + RMLookC (L, 1, 2) + L.nRow + C (L, 2, 8);
	Y.cw = (S.nWidth - 2 * L.nPad) / Y.nCols;
	Y.ch = (S.nHeight - L.nFoot - RMLookStatusH (L) - Y.y0) / Y.nRows;
	// 4:3 on the screen: the TV's logical pixels are 4/9 as wide as tall (8/9 with its 480 or 576 lines)
	const int nNum = !L.bComposite ? 4 : 3, nDen = !L.bComposite ? 3 : L.Full.nHeight >= 480 ? 2 : 1;
	Y.h = Y.ch - Y.cap - 2 * Y.g - C (L, 1, 4);
	Y.w = Y.h * nNum / nDen;
	if (Y.w > Y.cw - 4 * Y.g) Y.w = Y.cw - 4 * Y.g, Y.h = Y.w * nDen / nNum;
	return Y;
}

int CEmuStates::Top (const TLayout &Y) const		// the first item shown: whole rows, the selection in them
{
	const int nRow = nSel / Y.nCols, nTop = m_nTop / Y.nCols;
	return (nRow < nTop ? nRow : nRow >= nTop + Y.nRows ? nRow - Y.nRows + 1 : nTop) * Y.nCols;
}

bool CEmuStates::MoveTo (int nItem)
{
	nItem = std::max (0, std::min (nItem, (int) m_Items.size () - 1));
	const bool bMoved = nItem != nSel;
	nSel = nItem;
	return bMoved;
}

bool CEmuStates::Move (const TRMLook &L, int dx, int dy)
{
	const TLayout Y = Layout (L);
	const int n = (int) m_Items.size (), nTo = nSel + dx + dy * Y.nCols;
	if (dy > 0 && nTo >= n) return nSel / Y.nCols < (n - 1) / Y.nCols ? MoveTo (n - 1) : false;	// down into a shorter last row
	return nTo >= 0 && nTo < n ? MoveTo (nTo) : false;
}

CEmuStates::TPicture *CEmuStates::Picture (const std::string &rPath, int w, int h)
{
	for (TPicture &r : m_Pictures) if (!rPath.empty () && r.Path == rPath && r.w == w && r.h == h) return &r;
	return 0;
}

CEmuStates::TPicture *CEmuStates::Spare (const TRMLook &L, int w, int h)	// a picture's place nothing on the screen uses
{
	const TLayout Y = Layout (L);
	const int nTop = Top (Y), nShown = Y.nCols * Y.nRows;
	if (m_nBlock < w * h)		// the first time (or another mode: none within a boot)
	{
		m_Pictures.clear ();
		m_nBlock = w * h;
		for (int i = 0; i < nShown + 1; i++) m_Pictures.push_back ({"", 0, 0, false, (uint32_t *) malloc ((size_t) m_nBlock * 4)});
	}
	for (TPicture &r : m_Pictures)
	{
		bool bUsed = r.Path == "now";
		for (int i = nTop; i < nTop + nShown && i < (int) m_Items.size () && !r.Path.empty (); i++) bUsed |= m_Items[i].Path == r.Path;
		if (!bUsed && r.pPixels != 0)
		{
			r.w = w;
			r.h = h;
			r.bImage = false;
			return &r;
		}
	}
	return 0;
}

bool CEmuStates::LoadVisible (const TRMLook &L)
{
	const TLayout Y = Layout (L);
	const int nTop = m_nTop = Top (Y);
	static uint16_t s_Read[EMU_THUMB_W * EMU_THUMB_H];
	for (int i = nTop; i < nTop + Y.nCols * Y.nRows && i < (int) m_Items.size (); i++)
	{
		TEmuStateItem &I = m_Items[i];
		const std::string Key = I.Kind == EmuStateNew ? "now" : I.Path;
		if (Picture (Key, Y.w, Y.h) != 0) continue;
		TPicture *p = Spare (L, Y.w, Y.h);
		if (p == 0) return false;
		p->Path = Key;
		const uint16_t *pFrom = m_Thumb.size () == EMU_THUMB_W * EMU_THUMB_H ? m_Thumb.data () : 0;
		if (I.Kind != EmuStateNew)
		{
			pFrom = 0;
			TEmuStateHeader H;
			FILE *pFile = fopen (m_Card.Host (I.Path).c_str (), "rb");
			if (pFile != 0 && fread (&H, sizeof H, 1, pFile) == 1 && memcmp (H.Magic, MAGIC, 8) == 0)
			{
				I.nPlayedUs = H.nPlayedUs;
				I.Time = H.Time;
				H.Version[sizeof H.Version - 1] = '\0';
				I.Version = H.Version;
				if (   H.nThumbAt == sizeof H && H.nThumbW == EMU_THUMB_W && H.nThumbH == EMU_THUMB_H
				    && fread (s_Read, sizeof s_Read, 1, pFile) == 1) pFrom = s_Read;
			}
			if (pFile != 0) fclose (pFile);
			I.bRead = true;
		}
		if (pFrom != 0)
		{
			const bool bDim = I.Kind == EmuStateNew;	// behind SAVE STATE's disk
			uint32_t *const pTo = p->pPixels;
			const int w = Y.w;
			Resample (EMU_THUMB_W, EMU_THUMB_H, Y.w, Y.h, [=] (int x, int y) { return From565 (pFrom[y * EMU_THUMB_W + x]); },
				  [=] (int x, int y, uint32_t c)
			{
				if (bDim) c = ((c & 0xFF00FF) * 90 >> 8 & 0xFF00FF) | ((c & 0x00FF00) * 90 >> 8 & 0x00FF00);
				pTo[y * w + x] = 0xFF000000U | c;
			});
			p->bImage = true;
		}
		return true;			// one a pass: the screen stays alive
	}
	return false;
}

// SAVE STATE's icon: a floppy disk
static void Disk (const TRMSurface &S, int cx, int cy, int ux, int uy, uint32_t nInk, uint32_t nPaper)
{
	static const char *const Art[] = {
		"################ ", "#################", "###..........####", "###.......##.####", "###.......##.####", "###.......##.####", "###..........####",
		"#################", "#################", "##.............##", "##.............##", "##..#########..##", "##.............##", "##..#########..##",
		"##.............##", "##.............##", "#################"};
	for (int r = 0; r < 17; r++)
	{
		for (int c = 0; c < 17; c++)
		{
			if (Art[r][c] != ' ') RMFill (S, cx - 17 * ux / 2 + c * ux, cy - 17 * uy / 2 + r * uy, ux, uy, Art[r][c] == '#' ? nInk : nPaper);
		}
	}
}

static std::string Played (uint64_t nUs)
{
	if (nUs == NoTime) return "--:--";
	const unsigned s = (unsigned) (nUs / 1000000);
	char Text[24];
	snprintf (Text, sizeof Text, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
	return Text;
}

static std::string Date (const TEmuStateTime &T)
{
	static const char *const Months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	if (T.nYear == 0 || T.nMonth < 1 || T.nMonth > 12) return "no date";
	char Text[48];
	snprintf (Text, sizeof Text, "%u %s %u, %02u:%02u", T.nDay, Months[T.nMonth - 1], T.nYear, T.nHour, T.nMinute);
	return Text;
}

void CEmuStates::Draw (const TRMLook &L, uint64_t nPlayedUs, const char *pVideo)
{
	const TRMSurface &S = L.S;
	const TRMFont &T = *L.pText;
	const TLayout Y = Layout (L);
	const int nTop = m_nTop = Top (Y), nItems = (int) m_Items.size ();
	RMFill (L.Full, 0, 0, L.Full.nWidth, L.Full.nHeight, RMLookBack);
	const int y = RMLookHeader (L, 0, 0, -1), ty = y + (Y.y0 - y - T.nHeight) / 2;
	int nSaved = 0;
	for (const TEmuStateItem &r : m_Items) nSaved += r.Kind == EmuStateSaved || r.Kind == EmuStateMigrated;
	char Count[64];
	if (nSaved == 0) snprintf (Count, sizeof Count, "none yet");
	else if (nItems > Y.nCols * Y.nRows) snprintf (Count, sizeof Count, "%d of %d, newest first", nSel + 1, nItems);	// more than the screen shows
	else snprintf (Count, sizeof Count, "%d, newest first", nSaved);
	const int wCount = RMTextWidth (Count, T), x = L.nPad + RMText (S, L.nPad, ty, "SAVE STATES", T, RMLookCyan, RMLookBack) + 2 * T.nWidth;
	RMText (S, x, ty, m_OldBase.c_str (), T, RMLookDim, RMLookBack, S.nWidth - L.nPad - wCount - 2 * T.nWidth - x);
	RMTextRight (S, S.nWidth - L.nPad, ty, Count, T, RMLookDim, RMLookBack);
	for (int i = nTop; i < nItems && i < nTop + Y.nCols * Y.nRows; i++)
	{
		const TEmuStateItem &I = m_Items[i];
		const int q = i - nTop, cx = Y.x0 + q % Y.nCols * Y.cw + (Y.cw - Y.w) / 2, cy = Y.y0 + q / Y.nCols * Y.ch + Y.g;
		const bool bSel = i == nSel;
		const uint32_t Paper = bSel ? (bAskDelete ? RMLookFolder : RMLookCyan) : RMLookBack;
		if (bSel) RMFill (S, cx - Y.g, cy - Y.g, Y.w + 2 * Y.g, Y.h + Y.cap + 2 * Y.g, Paper);
		const TPicture *p = Picture (I.Kind == EmuStateNew ? std::string ("now") : I.Path, Y.w, Y.h);
		if (p != 0 && p->bImage)
		{
			for (int r = 0; r < Y.h && cy + r < S.nHeight; r++) memcpy (S.pPixels + (cy + r) * S.nPitch + cx, p->pPixels + r * Y.w, (size_t) Y.w * 4);
		}
		else
		{
			RMFill (S, cx, cy, Y.w, Y.h, RMLookHead);
			if (p != 0 && I.Kind != EmuStateNew)	// read: it has none
			{
				RMText (S, cx + (Y.w - RMTextWidth ("NO IMAGE", T)) / 2, cy + (Y.h - T.nHeight) / 2, "NO IMAGE", T, RMLookDim, RMLookHead);
			}
		}
		if (I.Kind == EmuStateNew)
		{
			const int u = C (L, 2, 6);
			Disk (S, cx + Y.w / 2, cy + Y.h / 2, L.bComposite ? 5 : u, u, RMLookFolder, RMLookSelText);
		}
		const std::string Label = I.Kind == EmuStateNew ? "SAVE STATE" : I.Kind == EmuStateUndo ? "UNDO LOAD" : I.Kind == EmuStateMigrated ? "SLOT " + I.Slot
					: I.bRead ? Played (I.nPlayedUs) : std::string ();
		RMText (S, cx + (Y.w - RMTextWidth (Label.c_str (), T)) / 2, cy + Y.h + (Y.cap - T.nHeight) / 2, Label.c_str (), T,
			bSel ? RMLookSelText : I.Kind == EmuStateNew || I.Kind == EmuStateUndo ? RMLookFolder : RMLookText, Paper);
	}
	const TEmuStateItem &I = m_Items[nSel];
	const std::string Left = I.Kind == EmuStateNew ? "A new state of the game now, played " + Played (nPlayedUs)
			       : !I.bRead ? std::string () : I.Kind == EmuStateUndo ? "The game before your last load, played " + Played (I.nPlayedUs)
			       : I.Kind == EmuStateMigrated ? "Migrated from slot " + I.Slot : "Played " + Played (I.nPlayedUs) + ", " + Date (I.Time);
	if (!Say.empty ()) RMLookStatusLine (L, Say.c_str (), "", RMLookFolder);
	else RMLookStatusLine (L, Left.c_str (), bAskDelete ? "D" RMLOOK_NORTH " again: delete" : I.Kind == EmuStateNew ? "ENTER to save" : "ENTER to load", RMLookFolder);
	const char *Keys[10];
	int k = 0;
	char Old[64];
	snprintf (Old, sizeof Old, L.bComposite ? "migrate %d old" : m_Old.size () == 1 ? "migrate %d old state" : "migrate %d old states", (int) std::min (m_Old.size (), (size_t) 35));
	Keys[k++] = "ENTER", Keys[k++] = I.Kind == EmuStateNew ? "save" : "load";
	if (I.Kind != EmuStateNew) Keys[k++] = "D" RMLOOK_NORTH, Keys[k++] = "delete";
	if (!m_Old.empty ()) Keys[k++] = "M" RMLOOK_WEST, Keys[k++] = Old;
	Keys[k++] = "ESC", Keys[k++] = "back", Keys[k] = 0;
	RMLookFooter (L, Keys, L.bComposite ? "" : pVideo);
	if (L.bComposite)
	{
		const int nX = (int) ((S.pPixels - L.Full.pPixels) % L.Full.nPitch), nY = (int) ((S.pPixels - L.Full.pPixels) / L.Full.nPitch);
		RMExtendMargins (L.Full, nX, nY);
	}
}
