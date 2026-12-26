// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// emu_credits: a machine's credit section (METALCPC's CPCESP and METALZX's ESPECTRUM): the outer
// screen's second "list" is no list but a screen crediting the emulator inside (its logo, its author, its project, its link
// and a QR code to it) with "Press ENTER to start ...", ENTER starting the emulator alone (its own menus), ESC asked again
// before the launcher as every section, the section keys the platform's. The look is centred.
// Portable (rmui, rmlook, qrcodegen): the Pi and the PC's drafts draw the same.
//
// A machine fills a TEmuCredits, calls EmuCreditsSet at its start, and points emu_machine_t's ui at emu_credits_ui; its outer
// description has two lists, the second the section's (its title the tab's, its files none). ENTER starts pAlonePath, a small
// file made when missing (the platform starts files); the machine's load_path knows it by its extension.
#ifndef RM_EMU_CREDITS_H
#define RM_EMU_CREDITS_H

#include "rmlook.h"
#include "emu_outer.h"

struct TEmuCredits
{
	const unsigned char	*pLogo;		// an EBF8 picture ("EBF8", width, height, a byte a pixel R2G2B2 as ESP32Lib's), or 0
	const char		*pAuthor;	// "by V\xED" "ctor Iborra (Eremus)" (Latin-1)
	const char		*pProject;	// "RetroESPMachine"
	const char		*pUrl;		// the QR code's: "https://retroespmachine.com/cpcesp/"
	const char		*pUrlShown;	// "retroespmachine.com/cpcesp"
	const char		*pAction;	// "Press ENTER to start CPCESP"
	const char		*pActionKey;	// the footer's: "start CPCESP"
	const char		*pAlonePath;	// ENTER starts it: "CPC/CPCESP.cpc"
	const char		*pAloneText;	// written into it when made
};

// The section's body between yTop and yBottom
void EmuCreditsDraw (const TRMLook &L, int yTop, int yBottom, const TEmuCredits &rCredits);

// The machine's screens: every machine's outer screen, its second list the credit section
void EmuCreditsSet (const emu_outer_t *pOuter, const TEmuCredits *pCredits);
extern "C" const struct emu_ui emu_credits_ui;

#endif
