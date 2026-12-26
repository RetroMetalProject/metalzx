// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESPectrum's side of the kernel (METALZX on emu_platform): its start, in place of src/main.cpp (app_main);
// the hook the patched loop calls between frames; GAMES' start of a game, taken there on ESPectrum's stack as its own menus do
// it (a snapshot loaded; a TAP on a 128K with ESPectrum's flash load, the game at once; a TZX inserted, the 128K's Tape Loader
// chosen, PLAY); ESPECTRUM mode's machine kept apart from GAMES' (as METALCPC's CPCESP mode). The kernel side
// (machine/zx.cpp) stays free of ESPectrum's headers.
#include <string.h>
#include <string>
#include "ESPectrum.h"
#include "ESPConfig.h"
#include "FileUtils.h"
#include "Snapshot.h"
#include "Tape.h"
#include "cpuESP.h"
#include "nvs.h"
#include "pi_port.h"
#include <circle/logger.h>

static const char From[] = "zxpi";

void pi_espectrum_run (void)
{
	ESPectrum::setup ();
	ESPectrum::loop ();		// forever
	for (;;)
	{
		pi_wait_vsync ();
	}
}

/* ---------------------------------------------------------------- ESPECTRUM mode's machine */

// ESPectrum keeps its settings in its NVS (SPECTRUM/nvs.txt); GAMES changes the machine (a snapshot's, which ESPectrum saves;
// a 128K for a tape), so ESPECTRUM mode keeps its own under keys of ours ("pi_arch", "pi_romset" in "storage"): put back each
// time ESPectrum starts alone, taken whenever it changes in that mode, never written from GAMES. The first time: ESPectrum's
// own start's
static std::string s_ModeArch, s_ModeRomSet;
static bool s_bInAloneMode;

static void ModeLoad (void)
{
	if (!s_ModeArch.empty ()) return;
	s_ModeArch = Config::arch;
	s_ModeRomSet = Config::romSet;
	nvs_handle_t h;
	if (nvs_open ("storage", NVS_READWRITE, &h) != ESP_OK) return;
	char Value[32];
	size_t n = sizeof Value;
	if (nvs_get_str (h, "pi_arch", Value, &n) == ESP_OK) s_ModeArch = Value;
	n = sizeof Value;
	if (nvs_get_str (h, "pi_romset", Value, &n) == ESP_OK) s_ModeRomSet = Value;
	nvs_close (h);
}

static void ModeSave (void)
{
	nvs_handle_t h;
	if (nvs_open ("storage", NVS_READWRITE, &h) != ESP_OK) return;
	nvs_set_str (h, "pi_arch", s_ModeArch.c_str ());
	nvs_set_str (h, "pi_romset", s_ModeRomSet.c_str ());
	nvs_commit (h);
	nvs_close (h);
	CLogger::Get ()->Write (From, LogNotice, "ESPECTRUM mode's machine: %s (%s)", s_ModeArch.c_str (), s_ModeRomSet.c_str ());
}

static void Machine (const std::string &rArch, const std::string &rRomSet)
{
	Config::requestMachine (rArch, rRomSet);
	ESPectrum::reset ();
}

static void ModeWatch (void)
{
	if (!s_bInAloneMode || (Config::arch == s_ModeArch && Config::romSet == s_ModeRomSet)) return;
	s_ModeArch = Config::arch;
	s_ModeRomSet = Config::romSet;
	ModeSave ();
}

/* ---------------------------------------------------------------- GAMES' start of a game */

static std::string s_Request;
static int s_nRequestMode;
static bool s_bRequest;
static unsigned s_nEmuFrames;
static unsigned s_nTypeAt, s_nPlayAt;		// a TZX's LOAD "" once the ROM is ready, then PLAY (0: none)

void pi_game_request (const char *pPath, int nMode)
{
	s_Request = pPath;
	s_nRequestMode = nMode;
	s_bRequest = true;
}

bool pi_game_waiting (void)
{
	return s_bRequest;
}

static void TakeGame (const std::string &rPath, int nMode)
{
	ModeLoad ();
	s_bInAloneMode = nMode == PI_START_ALONE;
	if (nMode == PI_START_ALONE)
	{
		Machine (s_ModeArch, s_ModeRomSet);
		CLogger::Get ()->Write (From, LogNotice, "ESPectrum alone (%s), its menus", s_ModeArch.c_str ());
		return;
	}
	std::string Ext = FileUtils::getLCaseExt (rPath);
	const std::string Path = rPath[0] == '/' ? rPath : "/" + rPath;
	const size_t nSlash = Path.rfind ('/');
	const std::string Dir = Path.substr (0, nSlash + 1), Name = Path.substr (nSlash + 1);
	if (Ext == "sna" || Ext == "z80" || Ext == "sp")
	{
		const bool bOK = LoadSnapshot (Path, "", "", 0xff);
		CLogger::Get ()->Write (From, LogNotice, "snapshot %s: %s", Path.c_str (), bOK ? "loaded" : "refused");
		return;
	}
	if (Ext == "tap" || Ext == "tzx")
	{
		Machine ("128K", "128K");		// GAMES' tapes on a 128K (their music)
		FileUtils::TAP_Path = Dir;
		if (Ext == "tap")
		{
			Config::flashload = true;	// ESPectrum's "R": the 128K's loader set up (FileZ80::loader128), the game at once
			Tape::LoadTape ("R" + Name);
		}
		else
		{
			Tape::LoadTape ("R" + Name);	// a TZX inserted; ENTER on the 128K's menu (Tape Loader, its LOAD "") once
			s_nTypeAt = s_nEmuFrames + 100;	// the menu is up (about 2 s), PLAY a second after
			s_nPlayAt = s_nTypeAt + 50;
		}
		CLogger::Get ()->Write (From, LogNotice, "tape %s (%s)", Path.c_str (), Ext.c_str ());
		return;
	}
	CLogger::Get ()->Write (From, LogWarning, "%s: not a game for METALZX", Path.c_str ());
}

/* ---------------------------------------------------------------- between frames */

unsigned pi_emu_frames (void)
{
	return s_nEmuFrames;
}

// The machine's frame is a 60 Hz one: the TK90X and TK95 with Microdigital's 60 Hz ALU (59,736 T-states, 59.86 Hz); every
// other machine runs about 50 Hz (the 48K 50.08, the 128K 50.02, the Pentagon 48.83)
bool pi_machine_60hz (void)
{
	return CPU::statesInFrame == TSTATES_PER_FRAME_TK_60;
}

void pi_frame_hook (void)
{
	s_nEmuFrames++;
	pi_joy_frame ();
	if (s_bRequest)
	{
		s_bRequest = false;
		TakeGame (s_Request, s_nRequestMode);
	}
	if (s_nTypeAt != 0 && s_nEmuFrames >= s_nTypeAt)
	{
		s_nTypeAt = 0;
		pi_ps2_type ("\n");			// the 128K menu's first row, Tape Loader
	}
	if (s_nPlayAt != 0 && s_nEmuFrames >= s_nPlayAt)
	{
		s_nPlayAt = 0;
		Tape::Play ();
	}
	ModeWatch ();
}
