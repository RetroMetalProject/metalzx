// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The Pi layer under ESPectrum (METALZX on emu_platform): what its parts (pi/*.cpp, under ESPectrum's
// own interfaces) and the kernel side (machine/zx.cpp: emu_platform's machine) give each other. ESPectrum runs on a stack of
// its own: every wait on it hands the core back to the platform, which presents, reads the input and runs the link.
#ifndef RM_ESPECTRUM_PI_PORT_H
#define RM_ESPECTRUM_PI_PORT_H

#include <stdint.h>
#include <stddef.h>

// ---- video (pi/vga_pi.cpp -> kernel)
// ESPectrum's frame: nWidth x nHeight bytes, a byte a pixel (R2G2B2 in bits 0-5, sync levels in 6-7, pixel x at byte x ^ 2),
// read by the kernel at each frame's end; 0: none while it changes
void pi_video_source (const uint8_t *pFrame, int nWidth, int nHeight);
int pi_video_mode (void);			// Config::videomode on the Pi: ESPectrum's VGA geometry, 320 x 240

// ---- the emulator's stack (kernel)
// The frame is done (the patched loop's pacing): the core back to the platform until its next frame
void pi_wait_vsync (void);
// ESPectrum's delayMicroseconds and FreeRTOS's waits: on ESPectrum's stack, the core back to the platform until the time has
// passed (a frame at least); on another task, Circle's scheduler
void pi_delay_us (int64_t nMicroSeconds);
void pi_task_wait (unsigned nMs);

// ---- the emulator (pi/zx_pi.cpp)
void pi_espectrum_run (void) __attribute__ ((noreturn));	// ESPectrum::setup (), then loop (), on its stack
void pi_frame_hook (void);			// once a frame on ESPectrum's stack, between frames (the patched loop)
unsigned pi_emu_frames (void);			// counted by pi_frame_hook
bool pi_machine_60hz (void);			// the machine's frame a 60 Hz one (a TK's 60 Hz ALU): the platform paces it at 60
// Start this game (a card path) at the next frame's end: PI_START_RUN (GAMES: a snapshot loaded, a tape with
// ESPectrum's flash load), PI_START_ALONE (the ESPECTRUM section: ESPectrum on its mode's machine, no game)
enum { PI_START_RUN, PI_START_ALONE };
void pi_game_request (const char *pPath, int nMode);
bool pi_game_waiting (void);			// asked for and not taken yet: one of ESPectrum's menus is open

// A save state, taken at the next frame's end as a game's start is: the emulator's own snapshot written to pPath or read
// from it, pExtra (PI_STATE_EXTRA bytes) what it leaves out. pi_state_done: 0 done, 1 not yet (a menu of its own is open), -1 it failed
#define PI_STATE_EXTRA	64
void pi_state_request (const char *pPath, bool bWrite, uint8_t *pExtra);
int pi_state_done (void);
void pi_state_cancel (void);

// ---- keyboard (pi/ps2controller_pi.cpp)
void pi_ps2_start (void);			// fabgl's PS2Controller::begin
void pi_ps2_poll (void);			// the kernel, before each frame: the platform's keys -> scancodes
void pi_ps2_inject (const uint8_t *pUsages, unsigned nUsages, unsigned nMs);
bool pi_ps2_type (const char *pText);
unsigned pi_ps2_pending (void);
void pi_key_usages (uint8_t Held[32], uint8_t Pressed[32]);	// kernel: emu_platform's keyboard

// ---- pads (kernel -> pi/joy_pi.cpp): players 1 and 2 as ESPectrum's joysticks, emu_platform's bits (EMU_PAD_*)
#define PI_PAD_A	0x01
#define PI_PAD_B	0x02
#define PI_PAD_SELECT	0x04
#define PI_PAD_START	0x08
#define PI_PAD_UP	0x10
#define PI_PAD_DOWN	0x20
#define PI_PAD_LEFT	0x40
#define PI_PAD_RIGHT	0x80
bool pi_pad (int nJoy, uint8_t *pBits);		// this frame's; false: no pad behind player nJoy + 1
void pi_joy_poll (void);			// ESPectrum::readKbdJoy (patched): the game's, then the menus'
void pi_joy_frame (void);			// pi_frame_hook: the next poll is the game's
unsigned pi_joy_held (int nJoy);
unsigned pi_joy_pads (void);
bool pi_joy_force (int argc, char **argv, char *pReply, size_t nReplySize);

// ---- sound (pi/pwm_audio_pi.cpp -> kernel)
// One frame of ESPectrum's samples, 8-bit unsigned mono at nRate Hz
void pi_sound_frame (const uint8_t *pSamples, size_t nSamples, int nRate, int nVolume);

// ---- the card, the app (kernel)
const char *pi_settings_path (void);		// NVS's file: "SD:/SPECTRUM/nvs.txt"
void pi_restart (void) __attribute__ ((noreturn));	// esp_restart: this app again

#endif
