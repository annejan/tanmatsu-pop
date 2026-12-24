// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Host stand-in, see tools/host/build.sh.
#pragma once
#include <stdint.h>
#include <stddef.h>
typedef uint32_t TickType_t; typedef int BaseType_t; typedef unsigned UBaseType_t;
typedef int portMUX_TYPE; typedef void* TaskHandle_t; typedef struct hq* QueueHandle_t; typedef void* SemaphoreHandle_t; typedef int StaticSemaphore_t;
#define portMUX_INITIALIZER_UNLOCKED 0
#define taskENTER_CRITICAL(x) (void)(x)
#define taskEXIT_CRITICAL(x) (void)(x)
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(x) ((TickType_t)(x))
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
void vTaskDelay(TickType_t t);
#define taskYIELD() ((void)0)
#define vTaskDelete(x) ((void)0)
static inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*n,int s,void*a,int p,TaskHandle_t*h,int c){return pdFAIL;}
QueueHandle_t xQueueCreate(int n,int sz); void vQueueDelete(QueueHandle_t q);
int xQueueReceive(QueueHandle_t q,void*e,TickType_t t); int xQueueSend(QueueHandle_t q,const void*e,TickType_t t);
#define xQueueSendToFront xQueueSend
int uxQueueMessagesWaiting(QueueHandle_t q);
extern int h_lock;
#define xSemaphoreCreateRecursiveMutexStatic(m) ((void*)(m))
#define xSemaphoreCreateRecursiveMutex() ((void*)1)
#define vSemaphoreDelete(x) ((void)0)
#define xSemaphoreTakeRecursive(l,t) (h_lock++,1)
#define xSemaphoreGiveRecursive(l) (h_lock--,1)
