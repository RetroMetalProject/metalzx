// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// Folders for ESPectrum on the Pi: see dirent_pi.h. And access(), which newlib lacks here.
#include "dirent_pi.h"

#include <string.h>
#include <strings.h>
#include "rmfatfs.h"

struct TPiDir
{
	FATFS_DIR		Dir;
	struct pi_dirent	Entry;
	bool			bRoot;
};

// The launcher's entries in the card's root, out of ESPectrum's sight: its browser
// renames and deletes files and folders
static const char *const Protected[] =
{
	"APPS", "firmware", "overlays", "kernel8.img", "kernel8-rpi4.img", "config.txt", "cmdline.txt", "app.txt",
	"app.tmp", "video.txt", "video.tmp", "settings.txt", "raspmetal.txt", "bootcode.bin", "start.elf",
	"fixup.dat", "start4.elf", "fixup4.dat", "armstub8-rpi4.bin", "LICENCE.broadcom", "wpa_supplicant.conf",
	// METALZX: what the launcher has added since, and Windows' folder
	"kernel_2712.img", "launcher.txt", "devlink.txt", "LAUNCHER", "PADS", "RETROMETAL", "System Volume Information"
};

static bool IsProtected (const char *pName)
{
	for (const char *pProtected : Protected)
	{
		if (strcasecmp (pName, pProtected) == 0)
		{
			return true;
		}
	}
	const size_t n = strlen (pName);
	return n > 4 && strcasecmp (pName + n - 4, ".dtb") == 0;		// the boards' device trees
}

PI_DIR *pi_opendir (const char *pPath)
{
	PI_DIR *pDir = new PI_DIR;
	if (f_opendir (&pDir->Dir, pPath) != FR_OK)
	{
		delete pDir;
		return 0;
	}
	pDir->bRoot = pPath[0] == '\0' || strcmp (pPath, "/") == 0 || strcasecmp (pPath, "SD:/") == 0;

	return pDir;
}

struct pi_dirent *pi_readdir (PI_DIR *pDir)
{
	FILINFO Info;
	do
	{
		if (pDir == 0 || f_readdir (&pDir->Dir, &Info) != FR_OK || Info.fname[0] == '\0')
		{
			return 0;
		}
	}
	while (pDir->bRoot && IsProtected (Info.fname));
	pDir->Entry.d_ino = 0;
	pDir->Entry.d_type = (Info.fattrib & AM_DIR) ? DT_DIR : DT_REG;
	strncpy (pDir->Entry.d_name, Info.fname, sizeof pDir->Entry.d_name - 1);
	pDir->Entry.d_name[sizeof pDir->Entry.d_name - 1] = '\0';

	return &pDir->Entry;
}

int pi_closedir (PI_DIR *pDir)
{
	if (pDir == 0)
	{
		return -1;
	}
	f_closedir (&pDir->Dir);
	delete pDir;

	return 0;
}

// access(): not in circle-stdlib's newlib; ESPectrum asks whether a file is there (and writable)
extern "C" int access (const char *pPath, int nMode)
{
	FILINFO Info;
	if (pPath[0] == '\0' || strcmp (pPath, "/") == 0)
	{
		return 0;				// the root
	}
	if (f_stat (pPath, &Info) != FR_OK)
	{
		return -1;
	}
	if ((nMode & 2) && (Info.fattrib & AM_RDO))	// W_OK
	{
		return -1;
	}

	return 0;
}
