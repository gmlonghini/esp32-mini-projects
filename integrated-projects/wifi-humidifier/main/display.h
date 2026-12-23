#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

esp_err_t display_init(i2c_master_bus_handle_t bus_handle);
esp_err_t display_update(float temperature_c, float humidity_percent, bool reading_valid);
