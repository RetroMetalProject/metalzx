// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The platform's pads as ESPectrum's two joysticks (METALZX), after the ESP32-P4 version's joy_p4.cpp: players 1
// and 2 (emu_platform's pads, machine/zx.cpp: the stick already on the d-pad, Home the platform's menu) become fabgl's VK_JOY1*
// and VK_JOY2* keys in the keyboard's queue, as from ESPectrum's own ESPjoy adapter. ESPectrum maps them (Options > Joystick:
// Kempston, Sinclair 1 or 2, Cursor, Fuller, custom keys) and moves its menus with them.
//
// pi_joy_poll() runs from ESPectrum::readKbdJoy() (a RASPMETAL patch): once a frame on the emulator's stack, and in the menus'
// key loops. The first poll in a frame is the game's; later ones before the next frame (pi_frame_hook) are a menu's, where
// south and east swap: south chooses, east goes back (ESPectrum's own menus take B and C as OK and A as back).
//
// The layout: the d-pad = directions, A (BUTTONS' south and west) = A (fire for every joystick type), B = B (Kempston's second
// fire), Start = START, Select = F1, ESPectrum's menu: sent as Select is let go, unless Start
// came while it was held (Select + Start held is the platform's way to the launcher). Directions repeat as a held key (500 ms, then 91 ms), for the menus. A button held when
// a pad takes a joystick, or across a game-menu switch, is no press until let go.
#include <stdlib.h>
#include <string.h>
#include <circle/timer.h>
#include "fabgl.h"
#include "pi_port.h"


enum { J_LEFT, J_RIGHT, J_UP, J_DOWN, J_START, J_MODE, J_A, J_B, J_C, J_X, J_Y, J_Z, J_COUNT };	// fabgl's order
#define J_DIRS	((1 << J_LEFT) | (1 << J_RIGHT) | (1 << J_UP) | (1 << J_DOWN))

static const struct { uint8_t nBits; uint8_t j; } s_Map[] =		// METALZX: emu_platform's pad bits
{
	{PI_PAD_LEFT, J_LEFT}, {PI_PAD_RIGHT, J_RIGHT}, {PI_PAD_UP, J_UP}, {PI_PAD_DOWN, J_DOWN},
	{PI_PAD_START, J_START}, {PI_PAD_A, J_A}, {PI_PAD_B, J_B},		// Select: F1 (below)
};

static const char *const s_Names[J_COUNT] =
	{"left", "right", "up", "down", "start", "mode", "a", "b", "c", "x", "y", "z"};

#define TYPEMATIC_DELAY_US	500000
#define TYPEMATIC_PERIOD_US	91000

static uint16_t s_Held[2];		// what ESPectrum was told is down
static bool s_bPad[2];			// a pad behind the joystick at the last poll
static u32 s_Ignore[2];			// buttons held when the pad came or the mode changed, until let go
static u64 s_nRepeatNext[2];
static unsigned s_nPolls;		// since the last emulated frame
static bool s_bSelect[2];		// Select down at the last poll
static bool s_bSelectSpoilt[2];		// Start came while Select was down: no F1
static bool s_bMenu;

// the link's test input (zx joy): OR'ed into a joystick until a time
static uint16_t s_Force[2];
static u64 s_nForceUntil[2];

void pi_joy_frame (void)
{
	s_nPolls = 0;
}

static void Inject (fabgl::Keyboard *pKeyboard, int nJoy, int j, bool bDown)
{
	pKeyboard->injectVirtualKey ((fabgl::VirtualKey) (fabgl::VK_JOY1LEFT + nJoy * J_COUNT + j), bDown, false);
}


void pi_joy_poll (void)
{
	fabgl::Keyboard *pKeyboard = fabgl::PS2Controller::keyboard ();
	if (pKeyboard == nullptr)
	{
		return;
	}
	const u64 nNow = CTimer::GetClockTicks64 ();
	const bool bMenu = s_nPolls++ > 0;
	const bool bSwitched = bMenu != s_bMenu;
	s_bMenu = bMenu;
	for (int nJoy = 0; nJoy < 2; nJoy++)
	{
		uint16_t Want = 0;
		uint8_t nBits = 0;
		const bool bPad = pi_pad (nJoy, &nBits);	// METALZX: emu_platform's pads (the stick on the d-pad, Home its menu)
		if (bPad)
		{
			// held when the pad came, or across a game-menu switch: no press until let go
			if (!s_bPad[nJoy] || bSwitched)
			{
				s_Ignore[nJoy] = nBits;
			}
			s_Ignore[nJoy] &= nBits;
			nBits &= ~s_Ignore[nJoy];
			for (const auto &M : s_Map)
			{
				if (nBits & M.nBits)
				{
					Want |= 1 << M.j;
				}
			}
		}
		s_bPad[nJoy] = bPad;
		const bool bSelect = bPad && (nBits & PI_PAD_SELECT) != 0;	// Select: F1 as it is let go
		if (bSelect && (nBits & PI_PAD_START) != 0)
		{
			s_bSelectSpoilt[nJoy] = true;
		}
		if (!bSelect && s_bSelect[nJoy] && !s_bSelectSpoilt[nJoy])
		{
			pKeyboard->injectVirtualKey (fabgl::VK_F1, true, false);
			pKeyboard->injectVirtualKey (fabgl::VK_F1, false, false);
		}
		if (!bSelect)
		{
			s_bSelectSpoilt[nJoy] = false;
		}
		s_bSelect[nJoy] = bSelect;
		if (s_Force[nJoy] != 0)			// the link's, as if pressed on a pad
		{
			if (nNow >= s_nForceUntil[nJoy]) s_Force[nJoy] = 0;
			else Want |= s_Force[nJoy];
		}
		if (bMenu)					// south chooses (ESPectrum's B), east goes back (its A)
		{
			const uint16_t AB = Want & (1 << J_A | 1 << J_B);
			Want = (Want & ~AB) | (AB & 1 << J_A ? 1 << J_B : 0) | (AB & 1 << J_B ? 1 << J_A : 0);
		}

		const uint16_t Old = s_Held[nJoy];
		for (int j = 0; j < J_COUNT; j++)
		{
			const uint16_t Bit = 1 << j;
			if ((Want ^ Old) & Bit)
			{
				Inject (pKeyboard, nJoy, j, Want & Bit);
			}
		}
		if ((Want & ~Old) & J_DIRS)
		{
			s_nRepeatNext[nJoy] = nNow + TYPEMATIC_DELAY_US;
		}
		else if ((Want & J_DIRS) && nNow >= s_nRepeatNext[nJoy])
		{
			for (int j = J_LEFT; j <= J_DOWN; j++)
			{
				if (Want & (1 << j))
				{
					Inject (pKeyboard, nJoy, j, true);
				}
			}
			s_nRepeatNext[nJoy] = nNow + TYPEMATIC_PERIOD_US;
		}
		s_Held[nJoy] = Want;
	}

}

unsigned pi_joy_held (int nJoy)
{
	return nJoy == 0 || nJoy == 1 ? s_Held[nJoy] : 0;
}

unsigned pi_joy_pads (void)
{
	return (s_bPad[0] ? 1 : 0) + (s_bPad[1] ? 1 : 0);
}

// zx joy <1|2> <a+right...|none> [ms]: controls held as if pressed on a pad, for ms (default 100)
bool pi_joy_force (int argc, char **argv, char *pReply, size_t nReplySize)
{
	const int nJoy = argc > 0 ? atoi (argv[0]) - 1 : -1;
	if (argc < 2 || nJoy < 0 || nJoy > 1)
	{
		snprintf (pReply, nReplySize, "usage: zx joy <1|2> <left right up down start mode a b c x y z, '+' joined | none> [ms]");
		return false;
	}
	uint16_t Bits = 0;
	if (strcmp (argv[1], "none") != 0)
	{
		char Buffer[96];
		snprintf (Buffer, sizeof Buffer, "%s", argv[1]);
		char *pSave;
		for (char *p = strtok_r (Buffer, "+", &pSave); p != nullptr; p = strtok_r (nullptr, "+", &pSave))
		{
			int j = 0;
			while (j < J_COUNT && strcmp (p, s_Names[j]) != 0) j++;
			if (j == J_COUNT)
			{
				snprintf (pReply, nReplySize, "unknown control %s", p);
				return false;
			}
			Bits |= 1 << j;
		}
	}
	const unsigned nMs = argc > 2 ? (unsigned) atoi (argv[2]) : 100;
	s_nForceUntil[nJoy] = CTimer::GetClockTicks64 () + (u64) nMs * 1000;
	s_Force[nJoy] = Bits;
	snprintf (pReply, nReplySize, "joy%d=%03x ms=%u", nJoy + 1, Bits, nMs);

	return true;
}
