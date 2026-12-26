// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The parts of ESP-IDF 4.4 that ESPectrum and fabgl's keyboard use, on the Pi: types and
// constants as ESP-IDF declares them (as facts; no ESP-IDF code), implemented in pi/espidf_pi.cpp,
// pi/nvs_pi.cpp and pi/freertos_pi.cpp on Circle. Every header name ESPectrum includes ("esp_system.h",
// "nvs.h", "driver/gpio.h"...) is a one-line file in pi/include/ that includes this one.
#ifndef RM_ESPIDF_PI_H
#define RM_ESPIDF_PI_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CONFIG_IDF_TARGET		"raspmetal"
#define CONFIG_IDF_TARGET_RASPMETAL	1

// ---- errors
typedef int esp_err_t;
#define ESP_OK				0
#define ESP_FAIL			-1
#define ESP_ERR_NO_MEM			0x101
#define ESP_ERR_INVALID_ARG		0x102
#define ESP_ERR_INVALID_STATE		0x103
#define ESP_ERR_INVALID_SIZE		0x104
#define ESP_ERR_NOT_FOUND		0x105
#define ESP_ERR_NOT_SUPPORTED		0x106
#define ESP_ERR_TIMEOUT			0x107
#define ESP_ERR_NVS_BASE		0x1100
#define ESP_ERR_NVS_NOT_INITIALIZED	(ESP_ERR_NVS_BASE + 0x01)
#define ESP_ERR_NVS_NOT_FOUND		(ESP_ERR_NVS_BASE + 0x02)
#define ESP_ERR_NVS_TYPE_MISMATCH	(ESP_ERR_NVS_BASE + 0x03)
#define ESP_ERR_NVS_INVALID_LENGTH	(ESP_ERR_NVS_BASE + 0x0c)
#define ESP_ERR_NVS_NO_FREE_PAGES	(ESP_ERR_NVS_BASE + 0x0d)
#define ESP_ERR_NVS_NEW_VERSION_FOUND	(ESP_ERR_NVS_BASE + 0x10)
const char *esp_err_to_name (esp_err_t code);
#define ESP_ERROR_CHECK(x)		do { esp_err_t rc_ = (x); (void) rc_; } while (0)
#define ESP_ERROR_CHECK_WITHOUT_ABORT(x) (x)

// ---- attributes: placement in the ESP32's memories means nothing here
#define IRAM_ATTR
#define DRAM_ATTR
#define EXT_RAM_ATTR
#define RTC_NOINIT_ATTR
#define RTC_DATA_ATTR
#define RTC_FAST_ATTR
#define WORD_ALIGNED_ATTR		__attribute__ ((aligned (4)))
#define DMA_ATTR			WORD_ALIGNED_ATTR
#define NOINIT_ATTR
#define NOP()				__asm__ __volatile__ ("nop")
#define ESP_LOGE(tag, ...)		do { } while (0)
#define ESP_LOGW(tag, ...)		do { } while (0)
#define ESP_LOGI(tag, ...)		do { } while (0)
#define ESP_LOGD(tag, ...)		do { } while (0)
#define ESP_LOGV(tag, ...)		do { } while (0)

// ---- time, restart, the chip
int64_t esp_timer_get_time (void);		// microseconds since boot
void esp_restart (void) __attribute__ ((noreturn));
const char *esp_get_idf_version (void);

typedef enum { CHIP_ESP32 = 1 } esp_chip_model_t;
#define CHIP_FEATURE_EMB_FLASH		(1 << 0)
#define CHIP_FEATURE_WIFI_BGN		(1 << 1)
#define CHIP_FEATURE_BLE		(1 << 4)
#define CHIP_FEATURE_BT			(1 << 5)
typedef struct
{
	esp_chip_model_t	model;
	uint32_t		features;
	uint16_t		revision;
	uint8_t			cores;
} esp_chip_info_t;
void esp_chip_info (esp_chip_info_t *pInfo);
uint32_t spi_flash_get_chip_size (void);

typedef enum
{
	ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC, ESP_RST_INT_WDT,
	ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT, ESP_RST_SDIO
} esp_reset_reason_t;
esp_reset_reason_t esp_reset_reason (void);

uint32_t esp_efuse_get_pkg_ver (void);

// watchdogs: none here
static inline esp_err_t esp_task_wdt_init (uint32_t t, bool p) { (void) t; (void) p; return ESP_OK; }
static inline esp_err_t esp_task_wdt_add (TaskHandle_t h) { (void) h; return ESP_OK; }
static inline esp_err_t esp_task_wdt_delete (TaskHandle_t h) { (void) h; return ESP_OK; }
static inline esp_err_t esp_task_wdt_reset (void) { return ESP_OK; }

// ---- memory: one heap
#define MALLOC_CAP_EXEC			(1 << 0)
#define MALLOC_CAP_32BIT		(1 << 1)
#define MALLOC_CAP_8BIT			(1 << 2)
#define MALLOC_CAP_DMA			(1 << 3)
#define MALLOC_CAP_SPIRAM		(1 << 10)
#define MALLOC_CAP_INTERNAL		(1 << 11)
#define MALLOC_CAP_DEFAULT		(1 << 12)
typedef struct
{
	size_t	total_free_bytes;
	size_t	total_allocated_bytes;
	size_t	largest_free_block;
	size_t	minimum_free_bytes;
	size_t	allocated_blocks;
	size_t	free_blocks;
	size_t	total_blocks;
} multi_heap_info_t;
void *heap_caps_malloc (size_t nSize, uint32_t nCaps);
void *heap_caps_calloc (size_t n, size_t nSize, uint32_t nCaps);
void *heap_caps_realloc (void *p, size_t nSize, uint32_t nCaps);
void *heap_caps_aligned_alloc (size_t nAlign, size_t nSize, uint32_t nCaps);
void heap_caps_free (void *p);
size_t heap_caps_get_free_size (uint32_t nCaps);
size_t heap_caps_get_largest_free_block (uint32_t nCaps);
size_t heap_caps_get_minimum_free_size (uint32_t nCaps);
void heap_caps_get_info (multi_heap_info_t *pInfo, uint32_t nCaps);
size_t esp_get_free_heap_size (void);
size_t esp_get_minimum_free_heap_size (void);

// ---- GPIO, interrupts, the ESP32's peripherals: nothing behind them
typedef enum
{
	GPIO_NUM_NC = -1, GPIO_NUM_0 = 0, GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_3, GPIO_NUM_4, GPIO_NUM_5,
	GPIO_NUM_12 = 12, GPIO_NUM_13, GPIO_NUM_14, GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_18,
	GPIO_NUM_19, GPIO_NUM_21 = 21, GPIO_NUM_22, GPIO_NUM_23, GPIO_NUM_25 = 25, GPIO_NUM_26,
	GPIO_NUM_27, GPIO_NUM_32 = 32, GPIO_NUM_33, GPIO_NUM_34, GPIO_NUM_35, GPIO_NUM_36, GPIO_NUM_39 = 39,
	GPIO_NUM_MAX = 40
} gpio_num_t;
typedef enum
{
	GPIO_MODE_DISABLE = 0, GPIO_MODE_INPUT = 1, GPIO_MODE_OUTPUT = 2, GPIO_MODE_OUTPUT_OD = 6,
	GPIO_MODE_INPUT_OUTPUT_OD = 7, GPIO_MODE_INPUT_OUTPUT = 3
} gpio_mode_t;
typedef enum { GPIO_PULLUP_ONLY, GPIO_PULLDOWN_ONLY, GPIO_PULLUP_PULLDOWN, GPIO_FLOATING } gpio_pull_mode_t;
static inline esp_err_t gpio_set_direction (gpio_num_t n, gpio_mode_t m) { (void) n; (void) m; return ESP_OK; }
static inline esp_err_t gpio_set_level (gpio_num_t n, uint32_t l) { (void) n; (void) l; return ESP_OK; }
static inline int gpio_get_level (gpio_num_t n) { (void) n; return 1; }	// idle: no button pressed
static inline esp_err_t gpio_set_pull_mode (gpio_num_t n, gpio_pull_mode_t m) { (void) n; (void) m; return ESP_OK; }
static inline esp_err_t gpio_pullup_en (gpio_num_t n) { (void) n; return ESP_OK; }
static inline esp_err_t gpio_reset_pin (gpio_num_t n) { (void) n; return ESP_OK; }

typedef void *intr_handle_t;
typedef void (*intr_handler_t) (void *arg);
typedef int adc1_channel_t;
typedef struct lldesc_s { uint32_t dummy; } lldesc_t;
typedef enum { LEDC_TIMER_8_BIT = 8, LEDC_TIMER_10_BIT = 10 } ledc_timer_bit_t;
typedef enum { LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3 } ledc_channel_t;
typedef enum { LEDC_TIMER_0, LEDC_TIMER_1, LEDC_TIMER_2, LEDC_TIMER_3 } ledc_timer_t;
typedef enum { TIMER_GROUP_0, TIMER_GROUP_1 } timer_group_t;
typedef enum { TIMER_0, TIMER_1 } timer_idx_t;

// ---- the card: mounted by the kernel (rmfiles) before ESPectrum starts
typedef struct sdmmc_card_s { uint32_t dummy; } sdmmc_card_t;
typedef struct
{
	bool	format_if_mount_failed;
	int	max_files;
	size_t	allocation_unit_size;
} esp_vfs_fat_sdmmc_mount_config_t;
typedef esp_vfs_fat_sdmmc_mount_config_t esp_vfs_fat_mount_config_t;

// ---- NVS, in a file on the card (pi/nvs_pi.cpp)
typedef uint32_t nvs_handle_t;
typedef nvs_handle_t nvs_handle;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
typedef nvs_open_mode_t nvs_open_mode;
esp_err_t nvs_flash_init (void);
esp_err_t nvs_flash_erase (void);
esp_err_t nvs_open (const char *pNamespace, nvs_open_mode_t Mode, nvs_handle_t *pHandle);
void nvs_close (nvs_handle_t Handle);
esp_err_t nvs_commit (nvs_handle_t Handle);
esp_err_t nvs_erase_key (nvs_handle_t Handle, const char *pKey);
esp_err_t nvs_erase_all (nvs_handle_t Handle);
esp_err_t nvs_get_str (nvs_handle_t Handle, const char *pKey, char *pValue, size_t *pLength);
esp_err_t nvs_set_str (nvs_handle_t Handle, const char *pKey, const char *pValue);
esp_err_t nvs_get_u8 (nvs_handle_t Handle, const char *pKey, uint8_t *pValue);
esp_err_t nvs_set_u8 (nvs_handle_t Handle, const char *pKey, uint8_t Value);
esp_err_t nvs_get_i8 (nvs_handle_t Handle, const char *pKey, int8_t *pValue);
esp_err_t nvs_set_i8 (nvs_handle_t Handle, const char *pKey, int8_t Value);
esp_err_t nvs_get_u16 (nvs_handle_t Handle, const char *pKey, uint16_t *pValue);
esp_err_t nvs_set_u16 (nvs_handle_t Handle, const char *pKey, uint16_t Value);
esp_err_t nvs_get_i16 (nvs_handle_t Handle, const char *pKey, int16_t *pValue);
esp_err_t nvs_set_i16 (nvs_handle_t Handle, const char *pKey, int16_t Value);
esp_err_t nvs_get_u32 (nvs_handle_t Handle, const char *pKey, uint32_t *pValue);
esp_err_t nvs_set_u32 (nvs_handle_t Handle, const char *pKey, uint32_t Value);
esp_err_t nvs_get_i32 (nvs_handle_t Handle, const char *pKey, int32_t *pValue);
esp_err_t nvs_set_i32 (nvs_handle_t Handle, const char *pKey, int32_t Value);

// ---- flash partitions and OTA: no flash here (the custom ROMs and the firmware update, later or never)
typedef enum { ESP_PARTITION_TYPE_APP = 0, ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_TYPE_ANY = 0xff } esp_partition_type_t;
typedef enum
{
	ESP_PARTITION_SUBTYPE_APP_FACTORY = 0, ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10,
	ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11, ESP_PARTITION_SUBTYPE_DATA_OTA = 0x00,
	ESP_PARTITION_SUBTYPE_DATA_NVS = 0x02, ESP_PARTITION_SUBTYPE_DATA_FAT = 0x81,
	ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82, ESP_PARTITION_SUBTYPE_ANY = 0xff
} esp_partition_subtype_t;
typedef struct
{
	esp_partition_type_t	type;
	esp_partition_subtype_t	subtype;
	uint32_t		address;
	uint32_t		size;
	char			label[17];
	bool			encrypted;
} esp_partition_t;
const esp_partition_t *esp_partition_find_first (esp_partition_type_t Type, esp_partition_subtype_t Subtype,
						  const char *pLabel);
esp_err_t esp_partition_read (const esp_partition_t *p, size_t nOffset, void *pDest, size_t nSize);
esp_err_t esp_partition_write (const esp_partition_t *p, size_t nOffset, const void *pSrc, size_t nSize);
esp_err_t esp_partition_erase_range (const esp_partition_t *p, size_t nOffset, size_t nSize);
typedef uint32_t esp_ota_handle_t;
#define OTA_SIZE_UNKNOWN		0xffffffff
const esp_partition_t *esp_ota_get_running_partition (void);
const esp_partition_t *esp_ota_get_next_update_partition (const esp_partition_t *pStart);
const esp_partition_t *esp_ota_get_boot_partition (void);
esp_err_t esp_ota_begin (const esp_partition_t *p, size_t nSize, esp_ota_handle_t *pHandle);
esp_err_t esp_ota_write (esp_ota_handle_t Handle, const void *pData, size_t nSize);
esp_err_t esp_ota_end (esp_ota_handle_t Handle);
esp_err_t esp_ota_set_boot_partition (const esp_partition_t *p);

// ---- the SD card's mount, which ESPectrum's FileUtils calls (patched on the Pi)
typedef struct { int dummy; } sdmmc_host_t;
typedef struct { int dummy; } sdspi_device_config_t;

#ifdef __cplusplus
}
#endif

#endif
