// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
// metalzx (METALZX): the ZX Spectrum on components/emu_platform (machine/zx.cpp), ESPectrum by Víctor Iborra
#include <circle/startup.h>
#include "emu_platform.h"

extern "C" const emu_machine_t *zx_machine (void);

int main (void)
{
	if (emu_platform_run (zx_machine ()) == 1)
	{
		reboot ();
		return EXIT_REBOOT;
	}
	halt ();
	return EXIT_HALT;
}
