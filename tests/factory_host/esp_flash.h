#pragma once

#include "esp_err.h"

#include <stddef.h>
#include <stdint.h>

esp_err_t esp_flash_read(void* chip, void* buffer, uint32_t address, size_t length);
