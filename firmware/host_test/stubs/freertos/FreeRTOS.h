#pragma once

#include <stdint.h>

/* Host-only stand-in for the FreeRTOS calls used by drivers. */
typedef uint32_t TickType_t;
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define pdMS_TO_TICKS(ms) ((TickType_t)((ms) / 10))
typedef int BaseType_t;
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1

void stub_enter_critical(void);
void stub_exit_critical(void);
#define portENTER_CRITICAL(mux) ((void)(mux), stub_enter_critical())
#define portEXIT_CRITICAL(mux) ((void)(mux), stub_exit_critical())
