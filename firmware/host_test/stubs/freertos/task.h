#pragma once

#include "freertos/FreeRTOS.h"

void vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount(void);
unsigned uxTaskGetStackHighWaterMark(void *task);
BaseType_t xTaskDelayUntil(TickType_t *wake, TickType_t period);
BaseType_t xTaskCreate(void (*fn)(void *), const char *name, uint32_t stack, void *arg, unsigned prio, void *handle);
