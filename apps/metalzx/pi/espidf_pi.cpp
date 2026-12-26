// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// ESP-IDF's time, memory, chip and flash calls for ESPectrum on the Pi; see
// include/espidf_pi.h. NVS is in nvs_pi.cpp, FreeRTOS in freertos_pi.cpp.
#include "espidf_pi.h"

#include <circle/timer.h>
#include <stdio.h>
#include <stdlib.h>
#include "pi_port.h"

int64_t esp_timer_get_time (void)
{
	return (int64_t) CTimer::GetClockTicks64 ();		// Circle's clock counts microseconds
}

void esp_restart (void)
{
	pi_restart ();
}

const char *esp_get_idf_version (void)
{
	return "RetroMetal (Circle)";
}

void esp_chip_info (esp_chip_info_t *pInfo)
{
	pInfo->model = CHIP_ESP32;
	pInfo->features = 0;
	pInfo->revision = 3;		// ESPectrum: revision 3 or later is the Olimex's chip, fine for any
	pInfo->cores = 1;
}

uint32_t spi_flash_get_chip_size (void)
{
	return 4 * 1024 * 1024;
}

esp_reset_reason_t esp_reset_reason (void)
{
	return ESP_RST_POWERON;
}

uint32_t esp_efuse_get_pkg_ver (void)
{
	return 0;
}

const char *esp_err_to_name (esp_err_t code)
{
	static char s_Name[16];
	snprintf (s_Name, sizeof s_Name, "ESP_ERR_%X", (unsigned) code);
	return code == ESP_OK ? "ESP_OK" : s_Name;
}

// ---- memory: newlib's heap. ESPectrum asks for PSRAM's size (its "PSRAM" build) and the free memory
// for its information page; the figures say plenty

void *heap_caps_malloc (size_t nSize, uint32_t nCaps)
{
	return malloc (nSize);
}

void *heap_caps_calloc (size_t n, size_t nSize, uint32_t nCaps)
{
	return calloc (n, nSize);
}

void *heap_caps_realloc (void *p, size_t nSize, uint32_t nCaps)
{
	return realloc (p, nSize);
}

void *heap_caps_aligned_alloc (size_t nAlign, size_t nSize, uint32_t nCaps)
{
	return aligned_alloc (nAlign, (nSize + nAlign - 1) / nAlign * nAlign);
}

void heap_caps_free (void *p)
{
	free (p);
}

static const size_t PlentyBytes = 64 * 1024 * 1024;

size_t heap_caps_get_free_size (uint32_t nCaps)
{
	return PlentyBytes;
}

size_t heap_caps_get_largest_free_block (uint32_t nCaps)
{
	return PlentyBytes;
}

size_t heap_caps_get_minimum_free_size (uint32_t nCaps)
{
	return PlentyBytes;
}

void heap_caps_get_info (multi_heap_info_t *pInfo, uint32_t nCaps)
{
	memset (pInfo, 0, sizeof *pInfo);
	pInfo->total_free_bytes = (nCaps & MALLOC_CAP_SPIRAM) ? 4 * 1024 * 1024 : PlentyBytes;	// "4 MB PSRAM"
	pInfo->largest_free_block = pInfo->total_free_bytes;
	pInfo->minimum_free_bytes = pInfo->total_free_bytes;
}

size_t esp_get_free_heap_size (void)
{
	return PlentyBytes;
}

size_t esp_get_minimum_free_heap_size (void)
{
	return PlentyBytes;
}

// ---- flash partitions and OTA: none (no custom ROMs in flash, no firmware update from the card)

const esp_partition_t *esp_partition_find_first (esp_partition_type_t Type, esp_partition_subtype_t Subtype,
						  const char *pLabel)
{
	return 0;
}

esp_err_t esp_partition_read (const esp_partition_t *p, size_t nOffset, void *pDest, size_t nSize)
{
	return ESP_ERR_NOT_FOUND;
}

esp_err_t esp_partition_write (const esp_partition_t *p, size_t nOffset, const void *pSrc, size_t nSize)
{
	return ESP_ERR_NOT_FOUND;
}

esp_err_t esp_partition_erase_range (const esp_partition_t *p, size_t nOffset, size_t nSize)
{
	return ESP_ERR_NOT_FOUND;
}

const esp_partition_t *esp_ota_get_running_partition (void)
{
	return 0;
}

const esp_partition_t *esp_ota_get_next_update_partition (const esp_partition_t *pStart)
{
	return 0;
}

const esp_partition_t *esp_ota_get_boot_partition (void)
{
	return 0;
}

esp_err_t esp_ota_begin (const esp_partition_t *p, size_t nSize, esp_ota_handle_t *pHandle)
{
	return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t esp_ota_write (esp_ota_handle_t Handle, const void *pData, size_t nSize)
{
	return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t esp_ota_end (esp_ota_handle_t Handle)
{
	return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t esp_ota_set_boot_partition (const esp_partition_t *p)
{
	return ESP_ERR_NOT_SUPPORTED;
}
