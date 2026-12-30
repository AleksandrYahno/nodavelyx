#pragma once

#include <stdio.h>

/* Host-only stand-in. Arguments are type-checked but never printed. */
#define STUB_LOG(tag, ...)          \
    do {                            \
        (void)(tag);                \
        if (0) {                    \
            printf(__VA_ARGS__);    \
        }                           \
    } while (0)
#define ESP_LOGE(tag, ...) STUB_LOG(tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) STUB_LOG(tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) STUB_LOG(tag, __VA_ARGS__)
