// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESPectrum's sound output on the Pi: pwm_audio's calls (pi/pwm_audio.h). ESPectrum's audio
// task writes one frame of 8-bit unsigned mono samples at the machine's rate (31,250 Hz on the 48K) each
// frame; they go to the kernel (pi_sound_frame), which fits them to its sound device's rate.
#include "pwm_audio.h"
#include "pi_port.h"

static int s_nRate = 31250;
static int8_t s_nVolume = 0;
static bool s_bStarted;

esp_err_t pwm_audio_init (const pwm_audio_config_t *cfg)	{ return ESP_OK; }
esp_err_t pwm_audio_deinit (void)				{ s_bStarted = false; return ESP_OK; }
esp_err_t pwm_audio_start (void)				{ s_bStarted = true; return ESP_OK; }
esp_err_t pwm_audio_stop (void)					{ s_bStarted = false; return ESP_OK; }

esp_err_t pwm_audio_write (uint8_t *inbuf, size_t len, size_t *bytes_written, TickType_t ticks_to_wait)
{
	if (s_bStarted)
	{
		pi_sound_frame (inbuf, len, s_nRate, s_nVolume);
	}
	*bytes_written = len;

	return ESP_OK;
}

esp_err_t pwm_audio_set_param (int rate, ledc_timer_bit_t bits, int ch)	{ s_nRate = rate; return ESP_OK; }
esp_err_t pwm_audio_set_sample_rate (int rate)			{ s_nRate = rate; return ESP_OK; }
esp_err_t pwm_audio_set_volume (int8_t volume)			{ s_nVolume = volume; return ESP_OK; }
esp_err_t pwm_audio_get_volume (int8_t *volume)			{ *volume = s_nVolume; return ESP_OK; }

esp_err_t pwm_audio_get_param (int *rate, int *bits, int *ch)
{
	*rate = s_nRate;
	*bits = 8;
	*ch = 1;
	return ESP_OK;
}

esp_err_t pwm_audio_get_status (pwm_audio_status_t *status)
{
	*status = s_bStarted ? PWM_AUDIO_STATUS_BUSY : PWM_AUDIO_STATUS_IDLE;
	return ESP_OK;
}

// ESPectrum's free-running pacing trims by the ring's fill (128 = on target); the Pi paces by the display
uint32_t pwm_audio_rbstats (void)				{ return 128; }
