// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESPectrum's ZX keyboard (the ESPectrum board's own rubber keys, read through GPIOs) on the Pi: none,
// so ESPectrum takes the PS/2 keyboard path. In place of src/ZXKeyb.cpp, as the ESP32-P4 version does.
#include "ZXKeyb.h"

uint8_t ZXKeyb::ZXcols[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};	// a 0 bit: a key down
uint8_t ZXKeyb::Exists = 0;

void ZXKeyb::setup ()			{}
void ZXKeyb::check ()			{ Exists = 0; }
void ZXKeyb::process ()			{}
void ZXKeyb::ZXKbdRead (uint8_t mode)	{}
