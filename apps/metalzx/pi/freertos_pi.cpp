// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// FreeRTOS on Circle's cooperative scheduler, for ESPectrum: see include/freertos/FreeRTOS.h.
// Every task runs until it blocks; a blocking call yields to the others until it can go on or its time
// is up, so the emulator's frame, its audio task and fabgl's keyboard task take turns as they do on the
// ESP32's two cores, only one at a time.
#include "freertos/FreeRTOS.h"
#include "pi_port.h"

#include <circle/sched/scheduler.h>
#include <circle/sched/task.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <stdlib.h>
#include <string.h>

static const char From[] = "freertos";

// ---- tasks

struct TRMTaskPi
{
	CTask	*pTask;
};

class CFreeRTOSTask : public CTask
{
public:
	CFreeRTOSTask (TaskFunction_t pFunction, void *pParam, unsigned nStack)
	:	CTask (nStack, TRUE),
		m_pFunction (pFunction),
		m_pParam (pParam)
	{
	}

	void Run (void) override
	{
		m_pFunction (m_pParam);			// a FreeRTOS task never returns; if it does, it ends
	}

private:
	TaskFunction_t	m_pFunction;
	void		*m_pParam;
};

BaseType_t xTaskCreatePinnedToCore (TaskFunction_t pFunction, const char *pName, uint32_t nStackBytes,
				    void *pParam, UBaseType_t nPriority, TaskHandle_t *pHandle, BaseType_t nCore)
{
	// ESPectrum's sizes are the Xtensa's, in bytes; the A53's frames are larger: at least Circle's own
	unsigned nStack = 4 * nStackBytes;
	if (nStack < TASK_STACK_SIZE)
	{
		nStack = TASK_STACK_SIZE;
	}
	TRMTaskPi *pTask = new TRMTaskPi;
	pTask->pTask = new CFreeRTOSTask (pFunction, pParam, nStack);
	pTask->pTask->SetName (pName);
	if (pHandle != 0)
	{
		*pHandle = pTask;
	}
	CLogger::Get ()->Write (From, LogDebug, "task %s, %u bytes of stack", pName, nStack);
	pTask->pTask->Start ();

	return pdPASS;
}

BaseType_t xTaskCreate (TaskFunction_t pFunction, const char *pName, uint32_t nStackBytes, void *pParam,
			UBaseType_t nPriority, TaskHandle_t *pHandle)
{
	return xTaskCreatePinnedToCore (pFunction, pName, nStackBytes, pParam, nPriority, pHandle, 0);
}

void vTaskDelete (TaskHandle_t Task)
{
	CTask *pCurrent = CScheduler::Get ()->GetCurrentTask ();
	if (Task == 0 || Task->pTask == pCurrent)
	{
		pCurrent->Terminate ();			// does not return
	}
	// another task: not needed by ESPectrum (its tasks end themselves or run forever)
	CLogger::Get ()->Write (From, LogWarning, "vTaskDelete of another task ignored");
}

void vTaskDelay (TickType_t nTicks)
{
	pi_task_wait (nTicks);				// a tick is 1 ms; on ESPectrum's stack the platform's frames
}

void vTaskSuspend (TaskHandle_t Task)
{
	CTask *pTask = Task != 0 ? Task->pTask : CScheduler::Get ()->GetCurrentTask ();
	pTask->Suspend ();
}

void vTaskResume (TaskHandle_t Task)
{
	if (Task != 0)
	{
		Task->pTask->Resume ();
	}
}

TaskHandle_t xTaskGetCurrentTaskHandle (void)
{
	return 0;					// not used to compare tasks by ESPectrum
}

TickType_t xTaskGetTickCount (void)
{
	return (TickType_t) (CTimer::GetClockTicks64 () / 1000);
}

UBaseType_t uxTaskGetStackHighWaterMark (TaskHandle_t Task)
{
	return 4096;					// only shown in ESPectrum's debug log
}

void taskYIELD (void)
{
	pi_task_wait (0);
}

// ---- queues

struct TRMQueuePi
{
	unsigned	nLength;
	unsigned	nItemSize;
	unsigned	nHead;		// the next to receive
	unsigned	nCount;
	u8		*pItems;
	// a mutex (recursive or not): taken by this task, this many times; a plain semaphore: nOwner 0
	CTask		*pOwner;
	unsigned	nTaken;
	bool		bMutex;
};

// Until the condition holds or nTicks pass, yielding; FALSE on timeout
template <typename F> static bool WaitFor (F Ready, TickType_t nTicks)
{
	if (Ready ())
	{
		return true;
	}
	if (nTicks == 0)
	{
		return false;
	}
	const u64 nStart = CTimer::GetClockTicks64 ();
	for (;;)
	{
		pi_task_wait (0);
		if (Ready ())
		{
			return true;
		}
		if (nTicks != portMAX_DELAY && CTimer::GetClockTicks64 () - nStart >= (u64) nTicks * 1000)
		{
			return false;
		}
	}
}

QueueHandle_t xQueueCreate (UBaseType_t nLength, UBaseType_t nItemSize)
{
	TRMQueuePi *pQueue = new TRMQueuePi;
	memset (pQueue, 0, sizeof *pQueue);
	pQueue->nLength = nLength;
	pQueue->nItemSize = nItemSize;
	pQueue->pItems = nItemSize != 0 ? (u8 *) calloc (nLength, nItemSize) : 0;

	return pQueue;
}

void vQueueDelete (QueueHandle_t Queue)
{
	if (Queue != 0)
	{
		free (Queue->pItems);
		delete Queue;
	}
}

static void Put (QueueHandle_t Queue, const void *pItem, bool bFront)
{
	unsigned nIndex;
	if (bFront)
	{
		Queue->nHead = (Queue->nHead + Queue->nLength - 1) % Queue->nLength;
		nIndex = Queue->nHead;
	}
	else
	{
		nIndex = (Queue->nHead + Queue->nCount) % Queue->nLength;
	}
	if (Queue->nItemSize != 0)
	{
		memcpy (Queue->pItems + nIndex * Queue->nItemSize, pItem, Queue->nItemSize);
	}
	Queue->nCount++;
}

static BaseType_t Send (QueueHandle_t Queue, const void *pItem, TickType_t nTicks, bool bFront)
{
	if (!WaitFor ([Queue] { return Queue->nCount < Queue->nLength; }, nTicks))
	{
		return errQUEUE_FULL;
	}
	Put (Queue, pItem, bFront);

	return pdPASS;
}

BaseType_t xQueueSend (QueueHandle_t Queue, const void *pItem, TickType_t nTicks)
{
	return Send (Queue, pItem, nTicks, false);
}

BaseType_t xQueueSendToBack (QueueHandle_t Queue, const void *pItem, TickType_t nTicks)
{
	return Send (Queue, pItem, nTicks, false);
}

BaseType_t xQueueSendToFront (QueueHandle_t Queue, const void *pItem, TickType_t nTicks)
{
	return Send (Queue, pItem, nTicks, true);
}

BaseType_t xQueueOverwrite (QueueHandle_t Queue, const void *pItem)
{
	if (Queue->nCount == Queue->nLength)		// a queue of one, as FreeRTOS allows
	{
		Queue->nCount = 0;
	}
	Put (Queue, pItem, false);

	return pdPASS;
}

static BaseType_t Receive (QueueHandle_t Queue, void *pItem, TickType_t nTicks, bool bRemove)
{
	if (!WaitFor ([Queue] { return Queue->nCount > 0; }, nTicks))
	{
		return pdFALSE;
	}
	if (Queue->nItemSize != 0 && pItem != 0)
	{
		memcpy (pItem, Queue->pItems + Queue->nHead * Queue->nItemSize, Queue->nItemSize);
	}
	if (bRemove)
	{
		Queue->nHead = (Queue->nHead + 1) % Queue->nLength;
		Queue->nCount--;
	}

	return pdTRUE;
}

BaseType_t xQueueReceive (QueueHandle_t Queue, void *pItem, TickType_t nTicks)
{
	return Receive (Queue, pItem, nTicks, true);
}

BaseType_t xQueuePeek (QueueHandle_t Queue, void *pItem, TickType_t nTicks)
{
	return Receive (Queue, pItem, nTicks, false);
}

BaseType_t xQueueReset (QueueHandle_t Queue)
{
	Queue->nHead = 0;
	Queue->nCount = 0;

	return pdPASS;
}

UBaseType_t uxQueueMessagesWaiting (QueueHandle_t Queue)
{
	return Queue->nCount;
}

UBaseType_t uxQueueSpacesAvailable (QueueHandle_t Queue)
{
	return Queue->nLength - Queue->nCount;
}

// ---- semaphores: a count in a queue without items; a mutex also has an owner

static SemaphoreHandle_t NewSemaphore (unsigned nMax, unsigned nInitial, bool bMutex)
{
	SemaphoreHandle_t Sem = xQueueCreate (nMax, 0);
	Sem->nCount = nInitial;
	Sem->bMutex = bMutex;

	return Sem;
}

SemaphoreHandle_t xSemaphoreCreateBinary (void)
{
	return NewSemaphore (1, 0, false);
}

SemaphoreHandle_t xSemaphoreCreateMutex (void)
{
	return NewSemaphore (1, 1, true);
}

SemaphoreHandle_t xSemaphoreCreateRecursiveMutex (void)
{
	return NewSemaphore (1, 1, true);
}

SemaphoreHandle_t xSemaphoreCreateCounting (UBaseType_t nMax, UBaseType_t nInitial)
{
	return NewSemaphore (nMax, nInitial, false);
}

BaseType_t xSemaphoreTake (SemaphoreHandle_t Sem, TickType_t nTicks)
{
	if (!WaitFor ([Sem] { return Sem->nCount > 0; }, nTicks))
	{
		return pdFALSE;
	}
	Sem->nCount--;
	if (Sem->bMutex)
	{
		Sem->pOwner = CScheduler::Get ()->GetCurrentTask ();
		Sem->nTaken = 1;
	}

	return pdTRUE;
}

BaseType_t xSemaphoreGive (SemaphoreHandle_t Sem)
{
	if (Sem->nCount >= Sem->nLength)
	{
		return pdFALSE;
	}
	Sem->nCount++;
	Sem->pOwner = 0;
	Sem->nTaken = 0;

	return pdTRUE;
}

BaseType_t xSemaphoreTakeRecursive (SemaphoreHandle_t Sem, TickType_t nTicks)
{
	CTask *pCurrent = CScheduler::Get ()->GetCurrentTask ();
	if (Sem->nTaken != 0 && Sem->pOwner == pCurrent)
	{
		Sem->nTaken++;
		return pdTRUE;
	}

	return xSemaphoreTake (Sem, nTicks);
}

BaseType_t xSemaphoreGiveRecursive (SemaphoreHandle_t Sem)
{
	if (Sem->nTaken > 1)
	{
		Sem->nTaken--;
		return pdTRUE;
	}

	return xSemaphoreGive (Sem);
}

void vSemaphoreDelete (SemaphoreHandle_t Sem)
{
	vQueueDelete (Sem);
}
