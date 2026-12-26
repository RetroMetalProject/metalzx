// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// Force-included into ESPectrum's and fabgl's sources on the Pi (the Makefile's -include):
// what they took for granted from ESP-IDF 4.4 and its newlib.
#ifndef RM_ESPECTRUM_PI_H
#define RM_ESPECTRUM_PI_H

#include "espidf_pi.h"

#define ERR_OK		0		// lwIP's "no error", which came in with Wi-Fi; compared with rename()

// ESPectrum's file browser reads d_type: newlib's names first, then ours in their place
#include <dirent.h>
#include "dirent_pi.h"
#define dirent		pi_dirent
#define DIR		PI_DIR
#define opendir		pi_opendir
#define readdir		pi_readdir
#define closedir	pi_closedir

#endif
