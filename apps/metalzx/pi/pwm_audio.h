// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The Pi's stand-in for Espressif's pwm_audio component as ESPectrum uses it, found before
// ESPectrum's own copy through the include order: the same declarations (as facts), each frame's
// samples handed to the kernel's sound device (pi/pwm_audio_pi.cpp, pi_sound_frame).
#ifndef RM_PWM_AUDIO_PI_H
#define RM_PWM_AUDIO_PI_H

#include "espidf_pi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
	timer_group_t		tg_num;			// not used
	timer_idx_t		timer_num;		// not used
	int			gpio_num_left;		// not used
	int			gpio_num_right;		// not used
	ledc_channel_t		ledc_channel_left;	// not used
	ledc_channel_t		ledc_channel_right;	// not used
	ledc_timer_t		ledc_timer_sel;		// not used
	ledc_timer_bit_t	duty_resolution;	// the samples' bits (8)
	uint32_t		ringbuf_len;		// not used
} pwm_audio_config_t;

typedef enum { PWM_AUDIO_STATUS_UN_INIT = 0, PWM_AUDIO_STATUS_IDLE = 1, PWM_AUDIO_STATUS_BUSY = 2 } pwm_audio_status_t;
typedef enum { PWM_AUDIO_CH_MONO = 0, PWM_AUDIO_CH_STEREO = 1, PWM_AUDIO_CH_MAX } pwm_audio_channel_t;

esp_err_t pwm_audio_init (const pwm_audio_config_t *cfg);
esp_err_t pwm_audio_deinit (void);
esp_err_t pwm_audio_start (void);
esp_err_t pwm_audio_stop (void);
esp_err_t pwm_audio_write (uint8_t *inbuf, size_t len, size_t *bytes_written, TickType_t ticks_to_wait);
esp_err_t pwm_audio_set_param (int rate, ledc_timer_bit_t bits, int ch);
esp_err_t pwm_audio_set_sample_rate (int rate);
esp_err_t pwm_audio_set_volume (int8_t volume);
esp_err_t pwm_audio_get_volume (int8_t *volume);
esp_err_t pwm_audio_get_param (int *rate, int *bits, int *ch);
esp_err_t pwm_audio_get_status (pwm_audio_status_t *status);
uint32_t pwm_audio_rbstats (void);

#ifdef __cplusplus
}
#endif

#endif
