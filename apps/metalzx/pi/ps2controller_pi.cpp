// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// fabgl's PS2Controller on the Pi, after the ESP32-P4 version's ps2controller_p4.cpp: a virtual PS/2
// keyboard on port 0 instead of the ESP32's ULP driver. fabgl's Keyboard (compiled unchanged) talks to
// it through the byte functions: getData() reads what the keyboard sent, sendData() sends it a command,
// which gets the reply a real keyboard gives (ACK, self-test, ID). pi_ps2_poll(), from the kernel's
// presenter at each refresh, turns rminput's USB key usages into scancode set 2 make and break codes,
// with a PS/2 keyboard's typematic repeat, so fabgl's layouts and ESPectrum's key handling work as they
// are. Port 1 (ESPectrum's mouse or ESPjoy) answers as a mouse but sends nothing yet.
#include <string.h>
#include <circle/timer.h>
#include "freertos/FreeRTOS.h"
#include "fabgl.h"
#include "rminput.h"
#include "pi_port.h"


namespace fabgl {

PS2Controller *    PS2Controller::s_instance = nullptr;
Keyboard *         PS2Controller::s_keyboard = nullptr;
KeybJoystick *     PS2Controller::s_keybjoystick = nullptr;
Mouse *            PS2Controller::s_mouse = nullptr;
bool               PS2Controller::s_keyboardAllocated = false;
bool               PS2Controller::s_keybjoystickAllocated = false;
bool               PS2Controller::s_mouseAllocated = false;
bool               PS2Controller::s_portEnabled[2];
intr_handle_t      PS2Controller::s_ULPWakeISRHandle;
bool               PS2Controller::s_parityError[2];
bool               PS2Controller::s_syncError[2];
bool               PS2Controller::s_CLKTimeOutError[2];
QueueHandle_t      PS2Controller::s_dataIn[2];
SemaphoreHandle_t  PS2Controller::s_portLock[2];
bool               PS2Controller::s_initDone = false;

}

// ---- the emulated devices: a keyboard on port 0, a mouse on port 1

struct TVirtualDevice
{
	bool	bMouse;
	uint8_t	ParamFor;		// a command waiting for its parameter byte (0: none)
	uint8_t	Last;			// the last byte sent, for RESEND
};
static TVirtualDevice s_Device[2] = {{false, 0, 0}, {true, 0, 0}};
static QueueHandle_t s_Rx[2];		// PS2Controller::s_dataIn (private), for the code outside the class

// device -> host bytes. A reply goes in front of any scancodes queued, as a real device answers a
// command before it sends more keys (several replies pushed in reverse order)
static void Reply (int nPort, const uint8_t *pBytes, int n)
{
	for (int i = n - 1; i >= 0; i--)
	{
		uint16_t w = pBytes[i];
		xQueueSendToFront (s_Rx[nPort], &w, 0);
	}
	if (n > 0)
	{
		s_Device[nPort].Last = pBytes[n - 1];
	}
}

static void DeviceReceive (int nPort, uint8_t Command)
{
	TVirtualDevice &D = s_Device[nPort];
	static const uint8_t ACK = 0xFA;
	if (D.ParamFor != 0)
	{
		const uint8_t Was = D.ParamFor;
		D.ParamFor = 0;
		if (!D.bMouse && Was == 0xF0 && Command == 0)		// which scancode set: 2
		{
			const uint8_t R[] = {ACK, 0x02};
			Reply (nPort, R, 2);
		}
		else
		{
			Reply (nPort, &ACK, 1);				// LEDs, set, typematic, rate...
		}
		return;
	}
	switch (Command)
	{
	case 0xFF:						// reset: ACK, self-test passed (+ mouse ID)
	{
		const uint8_t R[] = {ACK, 0xAA, 0x00};
		Reply (nPort, R, D.bMouse ? 3 : 2);
		break;
	}
	case 0xF2:						// identify
	{
		const uint8_t Keyboard[] = {ACK, 0xAB, 0x83}, Mouse[] = {ACK, 0x00};
		if (D.bMouse) Reply (nPort, Mouse, 2); else Reply (nPort, Keyboard, 3);
		break;
	}
	case 0xEE:						// echo
	{
		const uint8_t R = 0xEE;
		Reply (nPort, &R, 1);
		break;
	}
	case 0xFE:						// resend
		Reply (nPort, &D.Last, 1);
		break;
	case 0xE9:
		if (D.bMouse)					// status: stream mode, 4 counts/mm, 100/s
		{
			const uint8_t R[] = {ACK, 0x00, 0x02, 0x64};
			Reply (nPort, R, 4);
			break;
		}
		Reply (nPort, &ACK, 1);
		break;
	case 0xED:
	case 0xF0:						// keyboard: LEDs, scancode set (+ parameter)
		if (!D.bMouse)
		{
			D.ParamFor = Command;
		}
		Reply (nPort, &ACK, 1);
		break;
	case 0xF3:
	case 0xE8:						// typematic, sample rate, resolution
		D.ParamFor = Command;
		Reply (nPort, &ACK, 1);
		break;
	default:						// enable or disable scanning, defaults...
		Reply (nPort, &ACK, 1);
		break;
	}
}

namespace fabgl {

PS2Controller::PS2Controller ()
{
	if (s_instance == nullptr)
	{
		s_instance = this;
	}
}

PS2Controller::~PS2Controller ()
{
	end ();
	if (this == s_instance)
	{
		s_instance = nullptr;
	}
}

void PS2Controller::begin (gpio_num_t port0_clkGPIO, gpio_num_t port0_datGPIO, gpio_num_t port1_clkGPIO,
			   gpio_num_t port1_datGPIO)
{
	for (int p = 0; p < 2; p++)
	{
		if (s_dataIn[p] == 0)
		{
			s_dataIn[p] = xQueueCreate (64, sizeof (uint16_t));
		}
		if (s_portLock[p] == 0)
		{
			s_portLock[p] = xSemaphoreCreateRecursiveMutex ();
		}
		s_Rx[p] = s_dataIn[p];
		s_portEnabled[p] = true;
		s_parityError[p] = s_syncError[p] = s_CLKTimeOutError[p] = false;
	}
	s_initDone = true;
	pi_ps2_start ();
}

// As fabgl's own begin(preset), the GPIOs only passed through to the virtual ports
void PS2Controller::begin (PS2Preset preset, KbdMode keyboardMode)
{
	end ();
	begin (GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC);
	const bool bVirtualKeys = keyboardMode == KbdMode::GenerateVirtualKeys
				  || keyboardMode == KbdMode::CreateVirtualKeysQueue;
	const bool bQueue = keyboardMode == KbdMode::CreateVirtualKeysQueue;
	switch (preset)
	{
	case PS2Preset::KeyboardPort0_MousePort1:
	case PS2Preset::MousePort0:			// the mouse is always on port 1 here
	case PS2Preset::MousePort1:
	case PS2Preset::KeyboardPort1_MousePort0:
		setKeyboard (new Keyboard);
		keyboard ()->begin (bVirtualKeys, bQueue, 0);
		setMouse (new Mouse);
		mouse ()->begin (1);
		s_keyboardAllocated = s_mouseAllocated = true;
		break;
	default:					// keyboard only (no ESPjoy, no ZX keyboard)
		setKeyboard (new Keyboard);
		keyboard ()->begin (bVirtualKeys, bQueue, 0);
		s_keyboardAllocated = true;
		break;
	}
}

void PS2Controller::end ()
{
	if (s_initDone)
	{
		if (s_keyboardAllocated) delete s_keyboard;
		s_keyboard = nullptr;
		if (s_keybjoystickAllocated) delete s_keybjoystick;
		s_keybjoystick = nullptr;
		if (s_mouseAllocated) delete s_mouse;
		s_mouse = nullptr;
		s_keyboardAllocated = s_keybjoystickAllocated = s_mouseAllocated = false;
	}
}

bool PS2Controller::dataAvailable (int PS2Port)
{
	return s_dataIn[PS2Port] != 0 && uxQueueMessagesWaiting (s_dataIn[PS2Port]) > 0;
}

int PS2Controller::getData (int PS2Port, int timeOutMS)
{
	uint16_t w;
	if (s_dataIn[PS2Port] != 0 && xQueueReceive (s_dataIn[PS2Port], &w, msToTicks (timeOutMS)))
	{
		return w & 0xFF;
	}
	return -1;
}

void PS2Controller::sendData (uint8_t data, int PS2Port)
{
	if (s_dataIn[PS2Port] != 0)
	{
		DeviceReceive (PS2Port, data);
	}
}

void PS2Controller::disableRX (int PS2Port)
{
}

void PS2Controller::enableRX (int PS2Port)
{
}

bool PS2Controller::lock (int PS2Port, int timeOutMS)
{
	return s_portEnabled[PS2Port] ? xSemaphoreTakeRecursive (s_portLock[PS2Port], msToTicks (timeOutMS)) : true;
}

void PS2Controller::unlock (int PS2Port)
{
	if (s_portEnabled[PS2Port])
	{
		xSemaphoreGiveRecursive (s_portLock[PS2Port]);
	}
}

} // namespace fabgl

// ---- USB keyboard -> scancode set 2

// HID usage (keyboard page) -> set 2 make code; 0x100: the E0 prefix (the same mapping as the ESP32-P4 version's)
static const struct { uint8_t Usage; uint16_t Code; } s_Set2List[] =
{
	{0x04, 0x1C}, {0x05, 0x32}, {0x06, 0x21}, {0x07, 0x23}, {0x08, 0x24}, {0x09, 0x2B},	// a-f
	{0x0A, 0x34}, {0x0B, 0x33}, {0x0C, 0x43}, {0x0D, 0x3B}, {0x0E, 0x42}, {0x0F, 0x4B},	// g-l
	{0x10, 0x3A}, {0x11, 0x31}, {0x12, 0x44}, {0x13, 0x4D}, {0x14, 0x15}, {0x15, 0x2D},	// m-r
	{0x16, 0x1B}, {0x17, 0x2C}, {0x18, 0x3C}, {0x19, 0x2A}, {0x1A, 0x1D}, {0x1B, 0x22},	// s-x
	{0x1C, 0x35}, {0x1D, 0x1A},								// y z
	{0x1E, 0x16}, {0x1F, 0x1E}, {0x20, 0x26}, {0x21, 0x25}, {0x22, 0x2E},			// 1-5
	{0x23, 0x36}, {0x24, 0x3D}, {0x25, 0x3E}, {0x26, 0x46}, {0x27, 0x45},			// 6-0
	{0x28, 0x5A}, {0x29, 0x76}, {0x2A, 0x66}, {0x2B, 0x0D}, {0x2C, 0x29},			// Enter Esc Bksp Tab Space
	{0x2D, 0x4E}, {0x2E, 0x55}, {0x2F, 0x54}, {0x30, 0x5B}, {0x31, 0x5D}, {0x32, 0x5D},	// - = [ ] \ ISO#
	{0x33, 0x4C}, {0x34, 0x52}, {0x35, 0x0E}, {0x36, 0x41}, {0x37, 0x49}, {0x38, 0x4A},	// ; ' ` , . /
	{0x39, 0x58},										// Caps Lock
	{0x3A, 0x05}, {0x3B, 0x06}, {0x3C, 0x04}, {0x3D, 0x0C}, {0x3E, 0x03}, {0x3F, 0x0B},	// F1-F6
	{0x40, 0x83}, {0x41, 0x0A}, {0x42, 0x01}, {0x43, 0x09}, {0x44, 0x78}, {0x45, 0x07},	// F7-F12
	{0x47, 0x7E},										// Scroll Lock
	{0x49, 0x170}, {0x4A, 0x16C}, {0x4B, 0x17D}, {0x4C, 0x171}, {0x4D, 0x169}, {0x4E, 0x17A},// Ins Home PgUp Del End PgDn
	{0x4F, 0x174}, {0x50, 0x16B}, {0x51, 0x172}, {0x52, 0x175},				// Right Left Down Up
	{0x53, 0x77}, {0x54, 0x14A}, {0x55, 0x7C}, {0x56, 0x7B}, {0x57, 0x79}, {0x58, 0x15A},	// Num / * - + KPEnter
	{0x59, 0x69}, {0x5A, 0x72}, {0x5B, 0x7A}, {0x5C, 0x6B}, {0x5D, 0x73},			// KP1-KP5
	{0x5E, 0x74}, {0x5F, 0x6C}, {0x60, 0x75}, {0x61, 0x7D}, {0x62, 0x70}, {0x63, 0x71},	// KP6-KP9 KP0 KP.
	{0x64, 0x61}, {0x65, 0x12F}, {0x67, 0x0F},						// ISO \ Menu KP=
	{0xE0, 0x14}, {0xE1, 0x12}, {0xE2, 0x11}, {0xE3, 0x11F},				// LCtrl LShift LAlt LGUI
	{0xE4, 0x114}, {0xE5, 0x59}, {0xE6, 0x111}, {0xE7, 0x127},				// RCtrl RShift RAlt RGUI
};
static uint16_t s_Set2[256];		// by usage; 0: no key

#define USAGE_PRTSC		0x46
#define USAGE_PAUSE		0x48
#define USAGE_LCTRL		0xE0
#define USAGE_LSHIFT		0xE1

static void KeyboardSend (const uint8_t *pBytes, int n)
{
	for (int i = 0; i < n; i++)
	{
		uint16_t w = pBytes[i];
		xQueueSend (s_Rx[0], &w, 0);		// 64 bytes: enough for a refresh's keys
	}
}

static void KeyEdge (uint8_t Usage, bool bDown)
{
	if (Usage == USAGE_PRTSC)
	{
		static const uint8_t Make[] = {0xE0, 0x12, 0xE0, 0x7C}, Break[] = {0xE0, 0xF0, 0x7C, 0xE0, 0xF0, 0x12};
		if (bDown) KeyboardSend (Make, sizeof Make); else KeyboardSend (Break, sizeof Break);
		return;
	}
	if (Usage == USAGE_PAUSE)			// a make only: Pause has no break code
	{
		static const uint8_t Make[] = {0xE1, 0x14, 0x77, 0xE1, 0xF0, 0x14, 0xF0, 0x77};
		if (bDown) KeyboardSend (Make, sizeof Make);
		return;
	}
	const uint16_t Code = s_Set2[Usage];
	if (Code == 0)
	{
		return;
	}
	uint8_t Bytes[3];
	int n = 0;
	if (Code & 0x100) Bytes[n++] = 0xE0;
	if (!bDown) Bytes[n++] = 0xF0;
	Bytes[n++] = Code & 0xFF;
	KeyboardSend (Bytes, n);
}

static bool Repeats (uint8_t Usage)
{
	return Usage < 0xE0 && Usage != 0x39 && Usage != 0x47 && Usage != 0x53 && Usage != USAGE_PRTSC
	       && Usage != USAGE_PAUSE;
}

static inline bool Bit (const uint8_t *pMap, unsigned u)	{ return pMap[u / 8] & (1 << (u % 8)); }
static inline void SetBit (uint8_t *pMap, unsigned u)		{ pMap[u / 8] |= 1 << (u % 8); }

// The link's keys: held usages until a time, and text typed a key at a time
static uint8_t s_Injected[32];
static u64 s_nInjectedUntil;
static const unsigned InjectedMax = 256;
static struct { uint8_t Usage; uint8_t Modifier; } s_Typed[InjectedMax];	// Modifier: 0, Shift, Ctrl
static unsigned s_nTypedHead, s_nTypedCount;
static u64 s_nTypedNext;
#define TYPED_DOWN_US		80000
#define TYPED_GAP_US		120000		// the 48K's ROM takes the same key again only after 5 frames up

void pi_ps2_inject (const uint8_t *pUsages, unsigned nUsages, unsigned nMs)
{
	memset (s_Injected, 0, sizeof s_Injected);
	for (unsigned i = 0; i < nUsages; i++)
	{
		SetBit (s_Injected, pUsages[i]);
	}
	s_nInjectedUntil = CTimer::GetClockTicks64 () + (u64) nMs * 1000;
}

// A character as a Spectrum user types it on ESPectrum, whose Shift is CAPS SHIFT and Ctrl SYMBOL
// SHIFT: its key (a HID usage) and the modifier held with it; FALSE if none. Capitals with CAPS SHIFT,
// the symbols with SYMBOL SHIFT and the Spectrum key that carries them (" is SYMBOL SHIFT + P)
static bool UsageFromChar (char ch, uint8_t *pUsage, uint8_t *pModifier)
{
	*pModifier = 0;
	if (ch >= 'a' && ch <= 'z') { *pUsage = 0x04 + (ch - 'a'); return true; }
	if (ch >= 'A' && ch <= 'Z') { *pUsage = 0x04 + (ch - 'A'); *pModifier = USAGE_LSHIFT; return true; }
	if (ch >= '1' && ch <= '9') { *pUsage = 0x1E + (ch - '1'); return true; }
	if (ch == '0') { *pUsage = 0x27; return true; }
	if (ch == ' ') { *pUsage = 0x2C; return true; }
	if (ch == '\n') { *pUsage = 0x28; return true; }
	static const char Symbols[] = "!@#$%&'()_<>;\"=+-^:?/*,.";
	static const char Keys[]    = "1234567890rtoplkjhzcvbnm";
	const char *p = strchr (Symbols, ch);
	if (ch == '\0' || p == 0)
	{
		return false;
	}
	const char Key = Keys[p - Symbols];
	*pUsage = Key >= 'a' ? 0x04 + (Key - 'a') : Key == '0' ? 0x27 : 0x1E + (Key - '1');
	*pModifier = USAGE_LCTRL;

	return true;
}

bool pi_ps2_type (const char *pText)
{
	for (; *pText != '\0'; pText++)
	{
		uint8_t Usage, Modifier;
		if (!UsageFromChar (*pText, &Usage, &Modifier))
		{
			return false;
		}
		if (s_nTypedCount == InjectedMax)
		{
			return false;
		}
		const unsigned i = (s_nTypedHead + s_nTypedCount++) % InjectedMax;
		s_Typed[i].Usage = Usage;
		s_Typed[i].Modifier = Modifier;
	}

	return true;
}

unsigned pi_ps2_pending (void)
{
	return s_nTypedCount + (CTimer::GetClockTicks64 () < s_nInjectedUntil ? 1 : 0);
}

// Typematic, as a PS/2 keyboard at its defaults: the last key pressed repeats its make code after
// 500 ms, about 10.9 times a second (at the presenter's refreshes)
#define TYPEMATIC_DELAY_US	500000
#define TYPEMATIC_PERIOD_US	91000

void pi_ps2_start (void)
{
	static bool s_bStarted;
	if (s_bStarted)
	{
		return;
	}
	s_bStarted = true;
	for (const auto &E : s_Set2List)
	{
		s_Set2[E.Usage] = E.Code;
	}
}

void pi_ps2_poll (void)
{
	static uint8_t s_Previous[32];
	static uint8_t s_RepeatUsage;
	static u64 s_nRepeatNext;
	static bool s_bTypedDown;
	if (s_Rx[0] == 0)
	{
		return;					// PS2Controller not begun yet
	}

	uint8_t Held[32], Pressed[32];
	pi_key_usages (Held, Pressed);		// emu_platform's keyboard (machine/zx.cpp)
	const u64 nNow = CTimer::GetClockTicks64 ();
	if (nNow < s_nInjectedUntil)
	{
		for (unsigned b = 0; b < 32; b++)
		{
			Held[b] |= s_Injected[b];
			Pressed[b] |= s_Injected[b] & ~s_Previous[b];
		}
	}
	// typed text: each key down for 80 ms, then up for 120 ms, its modifier with it
	if (s_nTypedCount > 0 && nNow >= s_nTypedNext)
	{
		if (!s_bTypedDown)
		{
			s_bTypedDown = true;
			s_nTypedNext = nNow + TYPED_DOWN_US;
		}
		else
		{
			s_bTypedDown = false;
			s_nTypedHead = (s_nTypedHead + 1) % InjectedMax;
			s_nTypedCount--;
			s_nTypedNext = nNow + TYPED_GAP_US;
		}
	}
	if (s_nTypedCount > 0 && s_bTypedDown)
	{
		SetBit (Held, s_Typed[s_nTypedHead].Usage);
		if (s_Typed[s_nTypedHead].Modifier != 0)
		{
			SetBit (Held, s_Typed[s_nTypedHead].Modifier);
		}
	}

	// the edges since the last poll, in a keyboard's order: modifier presses, the other keys, modifier
	// releases (Shift down before '=' makes '+'). A key pressed and let go between two polls (Pressed,
	// not Held) is sent down then up
	for (unsigned u = 0xE0; u <= 0xE7; u++)
	{
		if (Bit (Held, u) && !Bit (s_Previous, u))
		{
			KeyEdge (u, true);
		}
	}
	for (unsigned u = 0x04; u < 0xE0; u++)
	{
		const bool bWas = Bit (s_Previous, u), bIs = Bit (Held, u), bTap = Bit (Pressed, u) && !bWas && !bIs;
		if (bTap)
		{
			KeyEdge (u, true);
			KeyEdge (u, false);
			continue;
		}
		if (bIs == bWas)
		{
			continue;
		}
		KeyEdge (u, bIs);
		if (bIs && Repeats (u))
		{
			s_RepeatUsage = u;
			s_nRepeatNext = nNow + TYPEMATIC_DELAY_US;
		}
		else if (!bIs && u == s_RepeatUsage)
		{
			s_RepeatUsage = 0;
		}
	}
	for (unsigned u = 0xE0; u <= 0xE7; u++)
	{
		if (!Bit (Held, u) && Bit (s_Previous, u))
		{
			KeyEdge (u, false);
		}
	}
	if (s_RepeatUsage != 0 && nNow >= s_nRepeatNext)
	{
		KeyEdge (s_RepeatUsage, true);
		s_nRepeatNext = nNow + TYPEMATIC_PERIOD_US;
	}
	memcpy (s_Previous, Held, sizeof s_Previous);
}
