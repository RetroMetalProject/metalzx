// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// RaspMetal: an emulator's save states: their files and the SAVE STATES screen. Portable: the card through rmbrowse's
// TRMBrowseCard and stdio (host/states_test.cpp runs it on the PC); emu_kernel.cpp has the keys, the machine and the frame.
//
// The files, in the game's folder:
//	.rmpsaves/<the game's file>.<the machine's state_id>-001.rms, -002 ...	a state; the higher the number, the newer
//	                                                   -undo.rms		UNDO LOAD: the game the last load replaced; loading it keeps nothing and leaves it; gone at the next save
//	                                                   -slot1.rms ...	an old <game>.st1 migrated
// Each: a header (TEmuStateHeader, 512 bytes), the thumbnail (RGB565, 320 x 240), the machine's state as it writes it. A file is
// written as .rmpsaves/saving.tmp and takes its name once it is whole.
#ifndef RM_EMU_STATES_H
#define RM_EMU_STATES_H

#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "emu_screens.h"
#include "rmbrowse.h"
#include "rmlook.h"

#define EMU_STATES_DIR		".rmpsaves"
#define EMU_THUMB_W		320
#define EMU_THUMB_H		240

struct TEmuStateTime { uint16_t nYear; uint8_t nMonth, nDay, nHour, nMinute, nSecond, nPad; };	// local; nYear 0: no clock

struct TEmuStateHeader
{
	char		Magic[8];		// "RMPSAVE1"
	uint32_t	nThumbAt, nThumbW, nThumbH;	// nThumbAt 0: none
	uint32_t	nStateAt, nStateBytes;
	uint32_t	nNumber;		// 0: UNDO LOAD's, or migrated
	uint64_t	nPlayedUs;		// the game's own time up to here; ~0: not known (migrated)
	TEmuStateTime	Time;
	uint32_t	nGameBytes, nGameCrc;	// the game's file; the CRC 0: not known (one read by its path)
	char		Machine[16];		// the state_id
	char		Version[32];		// the app's: "0.5.1 beta"
	char		Game[256];		// its file's name
	uint8_t		Spare[152];
};
static_assert (sizeof (TEmuStateHeader) == 512, "the header's size is the files'");

enum TEmuStateKind { EmuStateNew, EmuStateUndo, EmuStateSaved, EmuStateMigrated };

enum TEmuStateResult
{
	EmuStateOK,
	EmuStateNoRoom,			// not written: the card full, or refusing
	EmuStateNoUndo,			// not loaded: the game running couldn't be kept as UNDO LOAD (not written)
	EmuStateOther,			// not loaded: the machine refused it (another version's); the game running goes on
	EmuStateBad			// not loaded: the file isn't one, or is cut short
};

struct TEmuStateItem
{
	TEmuStateKind	Kind;
	std::string	Path;		// its card path ("" for EmuStateNew)
	unsigned	nNumber;
	std::string	Slot;		// migrated: "1" ... "Z"
	bool		bRead;		// the header read: the time and the date known
	uint64_t	nPlayedUs;
	TEmuStateTime	Time;
	std::string	Version;
};

// What the machine gives: its state out through emu_state_out and in through emu_state_in, true if it went well
struct TEmuStateMachine
{
	bool (*Write) (void);
	bool (*Read) (size_t nBytes);
};
bool EmuStateOut (const void *pData, size_t nBytes);	// what the platform's emu_state_out and emu_state_in call
bool EmuStateIn (void *pData, size_t nBytes);

class CEmuStates
{
public:
	// The game's states looked for: pId the machine's state_id, pOldExt its old states' extension without the slot (".st");
	// rGame the game now: its picture taken for the thumbnail and SAVE STATE's icon
	void Open (const TRMBrowseCard &rCard, const std::string &rDir, const std::string &rName, const std::string &rExt, const char *pId,
		   const char *pVersion, const char *pOldExt, uint32_t nGameBytes, uint32_t nGameCrc);
	void Take (const TEmuGame &rGame, bool b43);	// b43: the picture is the TV's 4:3 whatever its pixels
	void List (void);

	TEmuStateResult Save (const TEmuStateMachine &rMachine, uint64_t nPlayedUs, const TEmuStateTime &rTime);
	// *pPlayedUs: the game's own time in the state (kept as it was for a migrated one)
	TEmuStateResult Load (int nItem, const TEmuStateMachine &rMachine, uint64_t *pPlayedUs, const TEmuStateTime &rTime);
	bool Delete (int nItem);
	// The old states made the new files, each old one deleted once its copy is read back; Progress (the n-th of all, its slot)
	// before each. How many were made
	int Migrate (void (*pProgress) (int n, int nAll, const char *pSlot, void *pContext), void *pContext);

	const std::vector<TEmuStateItem> &Items (void) const	{ return m_Items; }	// [0]: EmuStateNew
	int Find (const char *pWhat) const;		// "undo", "12", "slot1": its item, or -1
	int OldStates (void) const			{ return (int) m_Old.size (); }

	// The screen. Key: an arrow or the like moved the selection (true). LoadVisible: pictures still to read, as many as fit in a
	// moment; true while it read some
	int		nSel = 0;
	bool		bAskDelete = false;
	std::string	Say;				// the status line in place of the selection's, amber
	bool Move (const TRMLook &L, int dx, int dy);
	bool MoveTo (int nItem);
	bool LoadVisible (const TRMLook &L);
	void Draw (const TRMLook &L, uint64_t nPlayedUs, const char *pVideo);

private:
	struct TLayout { int nCols, nRows, x0, y0, cw, ch, w, h, g, cap; };
	static TLayout Layout (const TRMLook &L);
	int Top (const TLayout &Y) const;
	std::string File (const char *pWhat) const;	// the card path of a state
	std::string Tmp (void) const;
	bool Write (const std::string &rPath, const TEmuStateMachine &rMachine, unsigned nNumber, uint64_t nPlayedUs, const TEmuStateTime &rTime);
	TEmuStateHeader Header (void) const;
	bool ReadHeader (FILE *pFile, TEmuStateHeader *pHeader);
	bool ReadState (const std::string &rPath, const TEmuStateMachine &rMachine, TEmuStateHeader *pHeader, bool *pBad);
	struct TPicture { std::string Path; int w, h; bool bImage; uint32_t *pPixels; };
	TPicture *Picture (const std::string &rPath, int w, int h);
	TPicture *Spare (const TRMLook &L, int w, int h);

	TRMBrowseCard		m_Card = {0, 0};
	std::string		m_Dir, m_File, m_Id, m_Version, m_OldBase, m_OldExt;
	uint32_t		m_nGameBytes = 0, m_nGameCrc = 0;
	std::vector<TEmuStateItem> m_Items;
	std::vector<std::string> m_Old;			// the old states' slots
	std::vector<uint16_t>	m_Thumb;		// the game now, EMU_THUMB_W x EMU_THUMB_H
	std::vector<TPicture>	m_Pictures;		// what the screen shows, at its size; the blocks kept (Circle's heap never gives
							// back one over 512 KB)
	int			m_nBlock = 0;		// each block's pixels
	int			m_nTop = 0;
};

#endif
