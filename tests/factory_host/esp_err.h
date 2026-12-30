#pragma once

typedef int esp_err_t;

#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define ESP_ERR_NVS_INVALID_HANDLE 0x1101

#include <stdio.h>
#include <stdlib.h>

#define ESP_ERROR_CHECK(x)                                          \
    do {                                                            \
        esp_err_t err_rc_ = (x);                                    \
        if (err_rc_ != ESP_OK) {                                    \
            fprintf(stderr, "ESP_ERROR_CHECK failed: 0x%x\n",       \
                    (unsigned)err_rc_);                             \
            abort();                                                \
        }                                                           \
    } while (0)
