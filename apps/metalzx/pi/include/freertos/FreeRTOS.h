// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// The FreeRTOS calls ESPectrum and fabgl's keyboard make, on Circle's cooperative scheduler (
//pi/freertos_pi.cpp): a task is a CTask, and a blocking call (a full or empty queue, a taken mutex,
// vTaskDelay) yields to the other tasks until it can go on or its time is up. Priorities and cores are
// ignored. One tick is 1 ms (ESPectrum's CONFIG_FREERTOS_HZ=1000). task.h, queue.h, semphr.h and
// timers.h include this file. Names and constants as FreeRTOS declares them (facts; no FreeRTOS code).
#ifndef RM_FREERTOS_PI_H
#define RM_FREERTOS_PI_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint8_t StackType_t;
typedef void (*TaskFunction_t) (void *);
typedef struct TRMTaskPi *TaskHandle_t;
typedef struct TRMQueuePi *QueueHandle_t;
typedef QueueHandle_t SemaphoreHandle_t;
typedef void *TimerHandle_t;
typedef struct { int dummy; } portMUX_TYPE;

#define pdTRUE				1
#define pdFALSE				0
#define pdPASS				1
#define pdFAIL				0
#define errQUEUE_FULL			0
#define errQUEUE_EMPTY			0
#define portMAX_DELAY			((TickType_t) 0xFFFFFFFFU)
#define configTICK_RATE_HZ		1000
#define portTICK_PERIOD_MS		((TickType_t) 1)
#define portTICK_RATE_MS		portTICK_PERIOD_MS
#define pdMS_TO_TICKS(ms)		((TickType_t) (ms))
#define configMAX_PRIORITIES		25
#define configMINIMAL_STACK_SIZE	768
#define tskIDLE_PRIORITY		0
#define tskNO_AFFINITY			0x7FFFFFFF
#define portNUM_PROCESSORS		1
#define portMUX_INITIALIZER_UNLOCKED	{0}
#define portENTER_CRITICAL(m)		((void) (m))
#define portEXIT_CRITICAL(m)		((void) (m))
#define portENTER_CRITICAL_ISR(m)	((void) (m))
#define portEXIT_CRITICAL_ISR(m)	((void) (m))
#define taskENTER_CRITICAL(m)		((void) (m))
#define taskEXIT_CRITICAL(m)		((void) (m))
#define portYIELD_FROM_ISR()		do { } while (0)
#define configASSERT(x)			((void) 0)
#define xPortGetCoreID()		0

// tasks
BaseType_t xTaskCreatePinnedToCore (TaskFunction_t pFunction, const char *pName, uint32_t nStackBytes,
				    void *pParam, UBaseType_t nPriority, TaskHandle_t *pHandle, BaseType_t nCore);
BaseType_t xTaskCreate (TaskFunction_t pFunction, const char *pName, uint32_t nStackBytes, void *pParam,
			UBaseType_t nPriority, TaskHandle_t *pHandle);
void vTaskDelete (TaskHandle_t Task);		// NULL: the calling task (does not return)
void vTaskDelay (TickType_t nTicks);		// 0: yield
void vTaskSuspend (TaskHandle_t Task);
void vTaskResume (TaskHandle_t Task);
TaskHandle_t xTaskGetCurrentTaskHandle (void);
TickType_t xTaskGetTickCount (void);
UBaseType_t uxTaskGetStackHighWaterMark (TaskHandle_t Task);
void taskYIELD (void);
#define portYIELD()			taskYIELD ()

// queues (copies of fixed-size items)
QueueHandle_t xQueueCreate (UBaseType_t nLength, UBaseType_t nItemSize);
void vQueueDelete (QueueHandle_t Queue);
BaseType_t xQueueSend (QueueHandle_t Queue, const void *pItem, TickType_t nTicks);
BaseType_t xQueueSendToBack (QueueHandle_t Queue, const void *pItem, TickType_t nTicks);
BaseType_t xQueueSendToFront (QueueHandle_t Queue, const void *pItem, TickType_t nTicks);
BaseType_t xQueueOverwrite (QueueHandle_t Queue, const void *pItem);
BaseType_t xQueueReceive (QueueHandle_t Queue, void *pItem, TickType_t nTicks);
BaseType_t xQueuePeek (QueueHandle_t Queue, void *pItem, TickType_t nTicks);
BaseType_t xQueueReset (QueueHandle_t Queue);
UBaseType_t uxQueueMessagesWaiting (QueueHandle_t Queue);
UBaseType_t uxQueueSpacesAvailable (QueueHandle_t Queue);
#define xQueueSendFromISR(q, p, w)		xQueueSend (q, p, 0)
#define xQueueSendToBackFromISR(q, p, w)	xQueueSendToBack (q, p, 0)
#define xQueueSendToFrontFromISR(q, p, w)	xQueueSendToFront (q, p, 0)
#define xQueueOverwriteFromISR(q, p, w)		xQueueOverwrite (q, p)
#define xQueueReceiveFromISR(q, p, w)		xQueueReceive (q, p, 0)
#define uxQueueMessagesWaitingFromISR(q)	uxQueueMessagesWaiting (q)

// semaphores and mutexes (a queue of one, with an owner for the recursive kind)
SemaphoreHandle_t xSemaphoreCreateBinary (void);
SemaphoreHandle_t xSemaphoreCreateMutex (void);
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex (void);
SemaphoreHandle_t xSemaphoreCreateCounting (UBaseType_t nMax, UBaseType_t nInitial);
BaseType_t xSemaphoreTake (SemaphoreHandle_t Sem, TickType_t nTicks);
BaseType_t xSemaphoreGive (SemaphoreHandle_t Sem);
BaseType_t xSemaphoreTakeRecursive (SemaphoreHandle_t Sem, TickType_t nTicks);
BaseType_t xSemaphoreGiveRecursive (SemaphoreHandle_t Sem);
void vSemaphoreDelete (SemaphoreHandle_t Sem);
#define xSemaphoreGiveFromISR(s, w)		xSemaphoreGive (s)
#define xSemaphoreTakeFromISR(s, w)		xSemaphoreTake (s, 0)

#ifdef __cplusplus
}
#endif

#endif
