#include "humidifier.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "esp_log.h"

#define HUMIDIFIER_NVS_NAMESPACE "humidifier"
#define CONTROL_PERIOD_MS 250
#define MIN_ON_OFF_SECONDS 1U
#define MAX_ON_OFF_SECONDS (24U * 60U * 60U)
#define MAX_SATURATION_SECONDS (24U * 60U * 60U)

static const char *TAG = "humidifier";

static struct
{
    SemaphoreHandle_t mutex;
    gpio_num_t relay_gpio;
    humidifier_config_t config;
    bool relay_on;
    bool sensor_valid;
    float temperature_c;
    float humidity_percent;
    int64_t phase_started_us;
    int64_t last_relay_change_us;
} state;

static int64_t now_us(void)
{
    return (int64_t)xTaskGetTickCount() * 1000000LL / configTICK_RATE_HZ;
}

void humidifier_config_defaults(humidifier_config_t *config)
{
    if (config == NULL)
    {
        return;
    }

    *config = (humidifier_config_t){
        .mode = HUMIDIFIER_MODE_MANUAL,
        .manual_on = false,
        .on_seconds = 30,
        .off_seconds = 30,
        .target_humidity = 60.0f,
        .saturation_seconds = 60,
    };
}

static bool config_is_valid(const humidifier_config_t *config)
{
    return config != NULL &&
           config->mode <= HUMIDIFIER_MODE_AUTOMATIC &&
           config->on_seconds >= MIN_ON_OFF_SECONDS &&
           config->on_seconds <= MAX_ON_OFF_SECONDS &&
           config->off_seconds >= MIN_ON_OFF_SECONDS &&
           config->off_seconds <= MAX_ON_OFF_SECONDS &&
           config->target_humidity >= 1.0f &&
           config->target_humidity <= 99.0f &&
           config->saturation_seconds <= MAX_SATURATION_SECONDS;
}

static void load_config(humidifier_config_t *config)
{
    humidifier_config_defaults(config);

    nvs_handle_t nvs;
    if (nvs_open(HUMIDIFIER_NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK)
    {
        return;
    }

    uint8_t mode = (uint8_t)config->mode;
    uint8_t manual_on = config->manual_on;
    nvs_get_u8(nvs, "mode", &mode);
    nvs_get_u8(nvs, "manual_on", &manual_on);
    nvs_get_u32(nvs, "on_seconds", &config->on_seconds);
    nvs_get_u32(nvs, "off_seconds", &config->off_seconds);
    nvs_get_u32(nvs, "saturation", &config->saturation_seconds);
    nvs_get_blob(nvs, "target", &config->target_humidity, &(size_t){sizeof(config->target_humidity)});
    config->mode = (humidifier_mode_t)mode;
    config->manual_on = manual_on != 0;
    nvs_close(nvs);

    if (!config_is_valid(config))
    {
        ESP_LOGW(TAG, "invalid configuration in storage; using defaults");
        humidifier_config_defaults(config);
    }
}

static esp_err_t save_config(const humidifier_config_t *config)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(HUMIDIFIER_NVS_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK)
    {
        return err;
    }

    err = nvs_set_u8(nvs, "mode", (uint8_t)config->mode);
    if (err == ESP_OK) err = nvs_set_u8(nvs, "manual_on", config->manual_on ? 1 : 0);
    if (err == ESP_OK) err = nvs_set_u32(nvs, "on_seconds", config->on_seconds);
    if (err == ESP_OK) err = nvs_set_u32(nvs, "off_seconds", config->off_seconds);
    if (err == ESP_OK) err = nvs_set_u32(nvs, "saturation", config->saturation_seconds);
    if (err == ESP_OK) err = nvs_set_blob(nvs, "target", &config->target_humidity, sizeof(config->target_humidity));
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
    return err;
}

static void set_relay_locked(bool on, int64_t timestamp_us)
{
    if (state.relay_on == on)
    {
        return;
    }

    gpio_set_level(state.relay_gpio, on ? 1 : 0);
    state.relay_on = on;
    state.last_relay_change_us = timestamp_us;
    ESP_LOGI(TAG, "Humidifier: %s", on ? "ON" : "OFF");
}

static void control_task(void *argument)
{
    (void)argument;

    while (true)
    {
        const int64_t timestamp_us = now_us();
        xSemaphoreTake(state.mutex, portMAX_DELAY);

        bool desired_on = false;
        if (state.config.mode == HUMIDIFIER_MODE_MANUAL)
        {
            desired_on = state.config.manual_on;
        }
        else if (state.config.mode == HUMIDIFIER_MODE_TIMED)
        {
            const uint32_t phase_seconds = state.relay_on ? state.config.on_seconds : state.config.off_seconds;
            if (timestamp_us - state.phase_started_us >= (int64_t)phase_seconds * 1000000LL)
            {
                desired_on = !state.relay_on;
                state.phase_started_us = timestamp_us;
            }
            else
            {
                desired_on = state.relay_on;
            }
        }
        else
        {
            if (!state.sensor_valid)
            {
                desired_on = false;
            }
            else
            {
                desired_on = state.humidity_percent < state.config.target_humidity;

                const int64_t saturation_us = (int64_t)state.config.saturation_seconds * 1000000LL;
                const bool saturation_elapsed = state.last_relay_change_us == 0 ||
                                                timestamp_us - state.last_relay_change_us >= saturation_us;
                if (desired_on != state.relay_on && !saturation_elapsed)
                {
                    desired_on = state.relay_on;
                }
            }
        }

        set_relay_locked(desired_on, timestamp_us);
        xSemaphoreGive(state.mutex);
        vTaskDelay(pdMS_TO_TICKS(CONTROL_PERIOD_MS));
    }
}

esp_err_t humidifier_init(gpio_num_t relay_gpio)
{
    state.mutex = xSemaphoreCreateMutex();
    if (state.mutex == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    state.relay_gpio = relay_gpio;
    state.relay_on = false;
    state.sensor_valid = false;
    state.phase_started_us = now_us();
    state.last_relay_change_us = 0;
    load_config(&state.config);

    if (state.config.mode == HUMIDIFIER_MODE_TIMED)
    {
        state.phase_started_us -= (int64_t)state.config.off_seconds * 1000000LL;
    }

    gpio_set_level(state.relay_gpio, 0);
    if (xTaskCreate(control_task, "humidifier_ctrl", 3072, NULL, 5, NULL) != pdPASS)
    {
        vSemaphoreDelete(state.mutex);
        state.mutex = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t humidifier_get_config(humidifier_config_t *config)
{
    if (config == NULL || state.mutex == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(state.mutex, portMAX_DELAY);
    *config = state.config;
    xSemaphoreGive(state.mutex);
    return ESP_OK;
}

esp_err_t humidifier_apply_config(const humidifier_config_t *config)
{
    if (!config_is_valid(config) || state.mutex == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = save_config(config);
    if (err != ESP_OK)
    {
        return err;
    }

    xSemaphoreTake(state.mutex, portMAX_DELAY);
    state.config = *config;
    state.phase_started_us = now_us();
    state.last_relay_change_us = 0;
    if (config->mode == HUMIDIFIER_MODE_TIMED && !state.relay_on)
    {
        state.phase_started_us -= (int64_t)config->off_seconds * 1000000LL;
    }
    xSemaphoreGive(state.mutex);
    return ESP_OK;
}

void humidifier_set_sensor_reading(float temperature_c, float humidity_percent, bool valid)
{
    if (state.mutex == NULL)
    {
        return;
    }

    xSemaphoreTake(state.mutex, portMAX_DELAY);
    state.temperature_c = temperature_c;
    state.humidity_percent = humidity_percent;
    state.sensor_valid = valid;
    xSemaphoreGive(state.mutex);
}

esp_err_t humidifier_get_status(humidifier_status_t *status)
{
    if (status == NULL || state.mutex == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(state.mutex, portMAX_DELAY);
    status->config = state.config;
    status->relay_on = state.relay_on;
    status->sensor_valid = state.sensor_valid;
    status->temperature_c = state.temperature_c;
    status->humidity_percent = state.humidity_percent;
    status->timed_remaining_seconds = 0;
    if (state.config.mode == HUMIDIFIER_MODE_TIMED)
    {
        const uint32_t phase_seconds = state.relay_on ? state.config.on_seconds : state.config.off_seconds;
        const int64_t elapsed_us = now_us() - state.phase_started_us;
        const uint32_t elapsed_seconds = elapsed_us > 0 ? (uint32_t)(elapsed_us / 1000000LL) : 0;
        status->timed_remaining_seconds = elapsed_seconds < phase_seconds ? phase_seconds - elapsed_seconds : 0;
    }
    xSemaphoreGive(state.mutex);
    return ESP_OK;
}
