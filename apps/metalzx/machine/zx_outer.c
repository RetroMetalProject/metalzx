/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (c) 2026 David Crespo Tascón */
/*
 * METALZX's outer screen (emu_outer.h): GAMES and the ESPECTRUM section (emu_platform's emu_credits). Its
 * keys as the guide's CONTROLS. Its decoration's colours: the Spectrum's stripes (red, yellow, green, cyan).
 */
#include "emu_outer.h"
#include "../version.h"

static const char *const s_Exts[] = {".sna", ".z80", ".sp", ".tap", ".tzx", 0};
static const char *const s_None[] = {".zx", 0};	/* the ESPECTRUM section lists nothing: its screen is emu_credits' */

static const emu_control_t s_Keyboard[] = {
	{"The keys", "the Spectrum's"}, {"Esc", "ESPectrum's menus"}, {"F1 to F11", "ESPectrum's own"}, {"F12", "this menu"},
	{"F12 held 2 s", "the launcher"}, {0, 0}};
static const emu_control_t s_Pads[] = {
	{"D-pad, left stick", "joystick"}, {"South, West", "fire"}, {"East, North", "fire 2 (Kempston)"},
	{"Select", "ESPectrum's menu (F1)"}, {"First pad", "joystick 1"}, {"Second pad", "joystick 2"}, {"Home", "this menu"},
	{"Select + Start held", "the launcher"},
	{0, 0}};
static const emu_controls_page_t s_Controls[] = {{"KEYBOARD", s_Keyboard}, {"PADS", s_Pads}};

// METALZX: the ZX Spectrum through ESPectrum; published on GitHub with a version
//
const emu_outer_t zx_outer = {
	"METALZX",
	{RMLOOK_DECO_VERTICAL, 4, {RMLOOK_RGB (0xD7, 0x00, 0x00), RMLOOK_RGB (0xD7, 0xD7, 0x00), RMLOOK_RGB (0x00, 0xD7, 0x00),
				   RMLOOK_RGB (0x00, 0xD7, 0xD7)}},
	2, {{"GAMES", s_Exts, "SPECTRUM", "No games here."}, {"ESPECTRUM", s_None, "SPECTRUM", ""}},	/* ESPECTRUM: emu_credits' screen */
	{"The ZX Spectrum for the Raspberry Pi, through ESPectrum",
	 "Built on Circle (Rene Stange) and circle-stdlib (Stephan M\xFChlstrasser); ESPectrum (V\xED" "ctor Iborra, Eremus).",
	 "Put your games in the SPECTRUM/ folder. Amstrad's ROMs by their permission. Not affiliated with Amstrad.", 0},
	2, s_Controls,
	"MetalZX", METALZX_VERSION, "https://github.com/RetroMetalProject/metalzx", 0, 0, 0, "metalzx"};
