// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The ZX Spectrum for components/emu_platform (METALZX): ESPectrum 1.4.15 (third_party/espectrum, Víctor Iborra's)
// behind an emu_machine_t, and the kernel side of its Pi layer (pi/pi_port.h), as METALCPC's. ESPectrum's loop never
// returns, so it runs on a stack of its own (machine/cothread.h): frame() switches to it, and it switches back at the end of
// each Spectrum frame (pi_wait_vsync) and in every wait of its menus (pi_task_wait, pi_delay_us), so the platform presents,
// reads the input and runs the link meanwhile. Its frame is ESP32Lib's VGA buffer, copied each frame as 32-bit pixels (rgb32):
// ESPectrum's CRT geometry, 352 x 272, the whole border (on PAL composite and on HDMI; VIDEO CROP
// 240 by default on HDMI); on composite's 60 Hz standards its VGA one, 320 x 240, in the middle of the 272 rows.
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <circle/sched/scheduler.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/startup.h>
#include "rmvideo.h"
#include "emu_platform.h"
#include "emu_outer.h"
#include "emu_credits.h"
#include "cothread.h"
#include "pi_port.h"

extern "C" const emu_outer_t zx_outer;		// machine/zx_outer.c
// GAMES and the ESPECTRUM section (emu_platform's emu_credits, METALCPC's look): RetroESPMachine's ESPectrum
// credited, ENTER ESPectrum alone with its menus
const unsigned char *ZxLogo (void);		// machine/zx_logo.cpp: ESPectrum's logo, from its messages.h
static TEmuCredits s_Credits = {
	nullptr, "by V\xED" "ctor Iborra (Eremus)", "RetroESPMachine", "https://retroespmachine.com/espectrum/",
	"retroespmachine.com/espectrum", "Press ENTER to start ESPectrum", "start ESPectrum", "SPECTRUM/ESPECTRUM.zx",
	"METALZX: ESPectrum alone, with its menus (the ESPECTRUM section)\n"};

static const char From[] = "zx";

#define WIDTH		352			// ESPectrum's CRT geometry; its VGA one (composite at 60 Hz) 320
#define ROWS		272			// the CRT geometry's; a shorter frame (the VGA one's 240, a TK's 60 Hz 224) in the middle
#define PITCH		(WIDTH * 4)
#define ZX_STACK	(2 * 1024 * 1024)	// ESPectrum's loop and its menus; on the heap

static const char *const EXTS[] = {".sna", ".z80", ".sp", ".tap", ".tzx", nullptr};

/* ---------------------------------------------------------------- ESPectrum on its own stack */

static cothread_t s_PlatformCo, s_ZxCo;
static uint8_t *s_pStack;
static bool s_bStarted;
static bool s_bInZx;				// ESPectrum's stack is running
static CTask *s_pMainTask;			// the platform's task, the one that runs frame()

static void ZxMain (void *)
{
	pi_espectrum_run ();
}

// ESPectrum's stack, between two of its frames or in a wait: the core back to the platform until its next frame()
static void ToPlatform (void)
{
	s_bInZx = false;
	cothread_switch (&s_ZxCo, &s_PlatformCo);
	s_bInZx = true;
}

// Only the platform's task runs ESPectrum's stack; fabgl's keyboard task (a FreeRTOS task: a Circle task) waits as Circle's
static bool OnZxStack (void)
{
	return s_bInZx && CScheduler::Get ()->GetCurrentTask () == s_pMainTask;
}

void pi_wait_vsync (void)
{
	if (OnZxStack ())
	{
		ToPlatform ();
		return;
	}
	CScheduler::Get ()->Yield ();
}

// A wait on the emulator's stack (its menus' vTaskDelay and delayMicroseconds): the core back to the platform a frame at a
// time until the time has passed. A wait that follows another closely is counted from where that one should have ended, not
// from its late return (a frame's granularity), so a run of short waits keeps their pace: a menu's 5 ms polls, the About
// box's 16 ms scroll steps (each wait a whole frame before)
static u64 s_nWaitEnd;

static void WaitOnStack (u64 nUs)
{
	const u64 nNow = CTimer::GetClockTicks64 ();
	const u64 nFrom = nNow >= s_nWaitEnd && nNow - s_nWaitEnd < 40000 ? s_nWaitEnd : nNow;
	s_nWaitEnd = nFrom + nUs;
	while (CTimer::GetClockTicks64 () < s_nWaitEnd)
	{
		ToPlatform ();
	}
}

void pi_task_wait (unsigned nMs)
{
	if (OnZxStack ())
	{
		WaitOnStack ((u64) nMs * 1000);
		return;
	}
	if (nMs == 0)
	{
		CScheduler::Get ()->Yield ();
	}
	else
	{
		CScheduler::Get ()->MsSleep (nMs);
	}
}

void pi_delay_us (int64_t nMicroSeconds)
{
	if (nMicroSeconds <= 0)
	{
		return;
	}
	if (OnZxStack ())
	{
		WaitOnStack ((u64) nMicroSeconds);
		return;
	}
	CScheduler::Get ()->usSleep ((unsigned) nMicroSeconds);
}

static bool Start (void)
{
	if (s_bStarted)
	{
		return true;
	}
	s_pStack = (uint8_t *) malloc (ZX_STACK);
	if (s_pStack == nullptr)
	{
		return false;
	}
	s_bStarted = true;
	s_pMainTask = CScheduler::Get ()->GetCurrentTask ();
	cothread_init (&s_ZxCo, s_pStack, ZX_STACK, ZxMain, nullptr);
	CLogger::Get ()->Write (From, LogNotice, "ESPectrum starting");
	return true;
}

/* ---------------------------------------------------------------- the picture */

static const uint8_t *s_pFrame;			// ESPectrum's VGA buffer (pi/vga_pi.cpp)
static int s_nFrameW, s_nFrameH;
static uint32_t s_Lut[256];			// a pixel byte's colour: R2G2B2 in bits 0-5 (bitluni's levels), sync in 6-7

void pi_video_source (const uint8_t *pFrame, int nWidth, int nHeight)
{
	s_pFrame = pFrame;
	s_nFrameW = nWidth;
	s_nFrameH = nHeight;
}

static void MakeLut (void)
{
	static const uint8_t Level[4] = {0x00, 0x55, 0xAA, 0xFF};
	for (unsigned i = 0; i < 256; i++)
	{
		s_Lut[i] = 0xFF000000U | (uint32_t) Level[i & 3] << 16 | (uint32_t) Level[(i >> 2) & 3] << 8 | Level[(i >> 4) & 3];
	}
}

// ESPectrum's video mode for this boot's output: its CRT geometry (2: 352 x 272, the whole border; the Spectrum's own lines on
// PAL's 288) on PAL composite and HDMI, its VGA one (0: 320 x 240) on composite's 60 Hz
// standards (240 lines)
int pi_video_mode (void)
{
	return CRMVideo::GetOutput () == RMVideoComposite && CRMVideo::GetDisplayHz () != 50 ? 0 : 2;
}

// The VGA buffer into the platform's frame: pixel x at byte x ^ 2 (the ESP32's I2S order), each a colour; a frame shorter
// than ROWS in the middle, black above and below (repeating its edge rows smeared the border's loading stripes)
static void CopyPicture (void)
{
	uint32_t *pOut = (uint32_t *) emu_framebuffer ();
	if (s_pFrame == nullptr)
	{
		memset (pOut, 0, PITCH * ROWS);
		return;
	}
	const int w = s_nFrameW < WIDTH ? s_nFrameW : WIDTH;
	const int h = s_nFrameH < ROWS ? s_nFrameH : ROWS;
	const int yTop = (ROWS - h) / 2;
	for (int y = 0; y < h; y++)
	{
		const uint8_t *pIn = s_pFrame + (size_t) y * s_nFrameW;
		uint32_t *pRow = pOut + (size_t) (yTop + y) * WIDTH;
		for (int x = 0; x < w; x++)
		{
			pRow[x] = s_Lut[pIn[x ^ 2]];
		}
	}
	for (int y = 0; y < yTop; y++)
	{
		memset (pOut + (size_t) y * WIDTH, 0, PITCH);
	}
	for (int y = yTop + h; y < ROWS; y++)
	{
		memset (pOut + (size_t) y * WIDTH, 0, PITCH);
	}
}

/* ---------------------------------------------------------------- the sound */

static int16_t s_Sound[2 * 2048];		// the last frame's, stereo
static int s_nSound;
static int s_nDcX, s_nDcY;

void pi_sound_frame (const uint8_t *pSamples, size_t nSamples, int nRate, int nVolume)
{
	(void) nRate;					// the platform stretches a frame's samples to the frame's time
	if (nSamples > 2048)
	{
		nSamples = 2048;
	}
	const int nGain = nVolume < -16 ? 0 : nVolume > 0 ? 16 : nVolume + 16;	// as ESPectrum's former kernel
	for (size_t i = 0; i < nSamples; i++)
	{
		const int x = pSamples[i] * nGain * 8;
		s_nDcY = x - s_nDcX + (int) ((s64) s_nDcY * 65405 / 65536);	// the DC away
		s_nDcX = x;
		const int16_t v = (int16_t) (s_nDcY > 32767 ? 32767 : s_nDcY < -32768 ? -32768 : s_nDcY);
		s_Sound[2 * i] = s_Sound[2 * i + 1] = v;
	}
	s_nSound = (int) nSamples;
}

/* ---------------------------------------------------------------- the platform's services */

void pi_key_usages (uint8_t Held[32], uint8_t Pressed[32])
{
	emu_key_usages (Held, Pressed);
}

const char *pi_settings_path (void)
{
	return "SD:/SPECTRUM/nvs.txt";			// ESPectrum's settings (its NVS), in the machine's folder
}

void pi_restart (void)
{
	reboot ();
	for (;;)
	{
	}
}

/* ---------------------------------------------------------------- the machine */

static unsigned s_nFrameUs, s_nFrameMaxUs, s_nFrames;

static char s_LastPath[256];			// the game started, for the menu's RESET
static int s_nLastMode;

static esp_err_t load_path (const char *name, const char *path, const char *ext)
{
	if (!Start ())
	{
		return ESP_FAIL;
	}
	// GAMES: the game run; the ESPECTRUM section: SPECTRUM/ESPECTRUM.zx, ESPectrum alone
	const int nMode = strcasecmp (ext, ".zx") == 0 ? PI_START_ALONE : PI_START_RUN;
	CLogger::Get ()->Write (From, LogNotice, "game %s (%s), %s", path, name, nMode == PI_START_ALONE ? "ESPectrum alone" : "run");
	snprintf (s_LastPath, sizeof s_LastPath, "%s", path);
	s_nLastMode = nMode;
	pi_game_request (path, nMode);			// taken on ESPectrum's stack between its frames (pi/zx_pi.cpp)
	return ESP_OK;
}

static esp_err_t load (const char *name, uint8_t *rom, size_t size)
{
	(void) name;
	(void) rom;
	(void) size;
	return ESP_ERR_NOT_SUPPORTED;
}

static void unload (void)
{
}

static uint8_t s_Pads[2];

bool pi_pad (int nJoy, uint8_t *pBits)		// the platform gives every player's bits; a player without a pad reads 0
{
	*pBits = nJoy == 0 || nJoy == 1 ? s_Pads[nJoy] : 0;
	return nJoy == 0 || nJoy == 1;
}

static void frame (const uint8_t pads[EMU_PADS])
{
	s_Pads[0] = pads[0];
	s_Pads[1] = pads[1];
	s_nSound = 0;
	if (!s_bStarted)
	{
		memset (emu_framebuffer (), 0, PITCH * ROWS);
		return;
	}
	// A game asked for while one of ESPectrum's menus is open (left there with F12): its ESC, until they are closed and the
	// game is taken (as METALCPC's)
	static unsigned s_nWaiting;
	s_nWaiting = pi_game_waiting () ? s_nWaiting + 1 : 0;
	if (s_nWaiting >= 10 && s_nWaiting % 15 == 10)
	{
		static const uint8_t Escape[] = {0x29};
		pi_ps2_inject (Escape, 1, 60);
	}
	pi_ps2_poll ();
	const unsigned nStart = CTimer::GetClockTicks ();
	s_bInZx = true;
	cothread_switch (&s_PlatformCo, &s_ZxCo);		// one Spectrum frame, or a wait in its menus
	s_bInZx = false;
	s_nFrameUs = CTimer::GetClockTicks () - nStart;
	s_nFrameMaxUs = s_nFrameUs > s_nFrameMaxUs ? s_nFrameUs : s_nFrameMaxUs;
	s_nFrames++;
	CopyPicture ();
}

static const int16_t *samples (int *n)
{
	*n = 0;
	return nullptr;
}

static const int16_t *samples_stereo (int *n)
{
	*n = s_nSound;
	return s_Sound;
}

// The platform's pacing (TIMING MACHINE), asked each frame: 60 Hz for a TK with its 60 Hz ALU, else 50 (the Pentagon's
// 48.83 Hz runs 2.4 % fast)
static bool pal (void)			{ return !s_bStarted || !pi_machine_60hz (); }
static int mapper (void)		{ return -1; }
// The menu's RESET ("ENTER again: reset the game"): the game started again as GAMES started it (the machine reset, the game
// loaded), or the emulator alone on its mode's machine
static void reset (void)
{
	if (s_LastPath[0] != '\0')
	{
		pi_game_request (s_LastPath, s_nLastMode);
	}
}
static int screen_width (void)		{ return pi_video_mode () == 2 ? 352 : 320; }	// known before ESPectrum's first frame
static const char *palette_label (int palette)	{ (void) palette; return "ZX"; }
static uint32_t color_rgb (uint8_t v, int palette)	{ (void) v; (void) palette; return 0; }
static cvbsfb_yuv_t color (uint8_t v, int palette)	{ (void) v; (void) palette; return (cvbsfb_yuv_t) {0, 0, 0}; }

/* ---------------------------------------------------------------- save states */

// ESPectrum's own snapshot, by a file of ours (it writes and reads by a name), and what it leaves out before it. Taken on its stack
// at a frame's end, so the machine runs a frame more first
#define STATE_FILE	"SPECTRUM/state.tmp"

static bool StateRun (bool bWrite, uint8_t *pExtra)
{
	if (!s_bStarted) return false;
	pi_state_request ("/" STATE_FILE, bWrite, pExtra);
	for (int i = 0; i < 20 && pi_state_done () == 1; i++)
	{
		s_bInZx = true;
		cothread_switch (&s_PlatformCo, &s_ZxCo);	// not frame (): the key that chose SAVE STATE isn't the machine's
		s_bInZx = false;
	}
	if (pi_state_done () == 1)
	{
		pi_state_cancel ();
		emu_state_why ("ESPectrum's own menu is open");
		return false;
	}
	CopyPicture ();
	return pi_state_done () == 0;
}

static int state_write (void)
{
	uint8_t Extra[PI_STATE_EXTRA];
	memset (Extra, 0, sizeof Extra);
	const bool bOK = StateRun (true, Extra) && emu_state_out (Extra, sizeof Extra) && emu_state_out_file (STATE_FILE);
	remove (STATE_FILE);
	return bOK ? 0 : -1;
}

static int state_read (size_t n)
{
	uint8_t Extra[PI_STATE_EXTRA];
	const bool bOK =    n > sizeof Extra && emu_state_in (Extra, sizeof Extra) && memcmp (Extra, "ZXS1", 4) == 0
			 && emu_state_in_file (STATE_FILE, n - sizeof Extra) && StateRun (false, Extra);
	remove (STATE_FILE);
	return bOK ? 0 : -1;
}

static int menu_caps (void)		{ return s_bStarted && s_nLastMode == PI_START_RUN ? EMU_CAP_STATES : 0; }	// GAMES' only

static void stat (char *out, size_t n)
{
	snprintf (out, n, "zx_frames=%u emu_frames=%u zx_us=%u zx_max_us=%u vga=%dx%d", s_nFrames, pi_emu_frames (),
		  s_nFrameUs, s_nFrameMaxUs, s_nFrameW, s_nFrameH);
}

static emu_machine_t MakeMachine (void)
{
	MakeLut ();
	emu_machine_t m;
	memset (&m, 0, sizeof m);
	m.id = "metalzx";				// METALZX; the machine's own folder SPECTRUM
	m.title = "SPECTRUM";
	m.dir = "SPECTRUM";
	m.exts = EXTS;
	s_Credits.pLogo = ZxLogo ();
	EmuCreditsSet (&zx_outer, &s_Credits);
	m.ui = &emu_credits_ui;				// GAMES and the ESPECTRUM section
	m.outer = &zx_outer;
	m.pitch = PITCH;
	m.palettes = 1;
	m.palette_label = palette_label;
	m.color = color;
	m.color_rgb = color_rgb;
	m.load = load;
	m.load_path = load_path;
	m.unload = unload;
	m.pal = pal;
	m.mapper = mapper;
	m.frame = frame;
	m.samples = samples;
	m.samples_stereo = samples_stereo;
	m.reset = reset;
	m.screen_width = screen_width;
	m.screen_height = ROWS;
	m.crop_rows = 240;				// HDMI: the middle 240 rows by default (VIDEO CROP: 270, 256, NONE...)
	m.rgb32 = true;
	m.keyboard_own = true;				// the Spectrum's keyboard, whole (ESPectrum's PS/2 table)
	m.esc_own = true;				// Esc is ESPectrum's (its menus); F12 (or a pad's Home) our menu
	m.fkeys_own = true;				// F1 to F11 ESPectrum's (F6 its ESP snapshots, F7 quick save, F11 reset)
	m.menu_caps = menu_caps;
	m.state_write = state_write;
	m.state_read = state_read;
	m.stat = stat;
	return m;
}

extern "C" const emu_machine_t *zx_machine (void)
{
	static emu_machine_t s_Machine = MakeMachine ();
	return &s_Machine;
}
