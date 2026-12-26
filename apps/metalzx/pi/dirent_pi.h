// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// Folders for ESPectrum on the Pi: circle-stdlib's struct dirent has no d_type, which
// ESPectrum's file browser reads (DT_DIR, DT_REG). These read FatFs's entries, with their attributes,
// and pi/espectrum_pi.h puts them in place of opendir, readdir and closedir in ESPectrum's sources.
// A stat() per entry would also do, but FatFs searches the folder for each: slow in a big folder.
// In the card's root, the launcher's entries (APPS/, firmware/, the boot and settings files) are left
// out, so ESPectrum's browser can't rename or delete them.
#ifndef RM_DIRENT_PI_H
#define RM_DIRENT_PI_H

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DT_UNKNOWN	0
#define DT_DIR		4
#define DT_REG		8

struct pi_dirent
{
	ino_t		d_ino;
	unsigned char	d_type;
	char		d_name[256];
};

typedef struct TPiDir PI_DIR;

PI_DIR *pi_opendir (const char *pPath);
struct pi_dirent *pi_readdir (PI_DIR *pDir);
int pi_closedir (PI_DIR *pDir);

#ifdef __cplusplus
}
#endif

#endif
