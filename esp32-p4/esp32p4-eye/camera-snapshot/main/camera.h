#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t camera_init(void);
esp_err_t camera_capture_rgb565(uint16_t *destination, size_t width, size_t height);
