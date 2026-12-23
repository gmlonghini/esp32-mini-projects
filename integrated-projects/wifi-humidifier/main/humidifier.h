#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"

typedef enum
{
    HUMIDIFIER_MODE_MANUAL = 0,
    HUMIDIFIER_MODE_TIMED,
    HUMIDIFIER_MODE_AUTOMATIC,
} humidifier_mode_t;

typedef struct
{
    humidifier_mode_t mode;
    bool manual_on;
    uint32_t on_seconds;
    uint32_t off_seconds;
    float target_humidity;
    uint32_t saturation_seconds;
} humidifier_config_t;

typedef struct
{
    humidifier_config_t config;
    bool relay_on;
    bool sensor_valid;
    float temperature_c;
    float humidity_percent;
    uint32_t timed_remaining_seconds;
} humidifier_status_t;

void humidifier_config_defaults(humidifier_config_t *config);
esp_err_t humidifier_init(gpio_num_t relay_gpio);
esp_err_t humidifier_get_config(humidifier_config_t *config);
esp_err_t humidifier_apply_config(const humidifier_config_t *config);
void humidifier_set_sensor_reading(float temperature_c, float humidity_percent, bool valid);
esp_err_t humidifier_get_status(humidifier_status_t *status);
