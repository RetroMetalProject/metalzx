// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESPectrum's audio input (a tape recorder on an ESP32 GPIO) on the Pi: none for now. In
// place of src/AudioIn.cpp, as the ESP32-P4 version does.
#include <stddef.h>
#include "AudioIn.h"

volatile uint8_t AudioIn::Status = AUDIOIN_STOP;
volatile uint8_t *AudioIn::Buffer = NULL;
volatile int AudioIn::Bufsize = 0;
volatile int AudioIn::sample_index = 0;
double AudioIn::Factor = 0;
uint64_t AudioIn::Basepos = 0;
volatile uint32_t *AudioIn::gpio_in = NULL;
volatile uint32_t AudioIn::gpio_mask = 0;

void AudioIn::Init ()			{}
void AudioIn::GPIOSetup ()		{}
void AudioIn::Start ()			{}
void AudioIn::Play ()			{}
void AudioIn::Stop ()			{ Status = AUDIOIN_STOP; }
void AudioIn::Pause ()			{}
void AudioIn::Resume ()			{}
void AudioIn::PrepareFrame ()		{}
uint8_t AudioIn::GetLevel ()		{ return 0; }
