#include <stdbool.h>

#include "aht10.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "display.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "humidifier.h"
#include "nvs_flash.h"
#include "web_server.h"

#define I2C_SDA_GPIO 32
#define I2C_SCL_GPIO 33
#define I2C_FREQUENCY_HZ 100000
#define RELAY_GPIO 26

static const char *TAG = "humidifier-wifi";

static esp_err_t start_access_point(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
    {
        ESP_LOGE(TAG, "network initialization failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
    {
        return err;
    }

    esp_netif_create_default_wifi_ap();
    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&wifi_init);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Wi-Fi initialization failed: %s", esp_err_to_name(err));
        return err;
    }

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = "Umidificador-ESP32",
            .password = "umidificador",
            .ssid_len = sizeof("Umidificador-ESP32") - 1,
            .channel = 1,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {.required = false},
        },
    };
    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err == ESP_OK)
        err = esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    if (err == ESP_OK)
        err = esp_wifi_start();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "failed to start access point: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "access point started: SSID=%s password=%s", wifi_config.ap.ssid, wifi_config.ap.password);
    return ESP_OK;
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus_handle;

    const gpio_config_t relay_config = {
        .pin_bit_mask = 1ULL << RELAY_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&relay_config));
    ESP_ERROR_CHECK(gpio_set_level(RELAY_GPIO, 0));
    ESP_ERROR_CHECK(humidifier_init(RELAY_GPIO));
    ESP_ERROR_CHECK(start_access_point());
    ESP_ERROR_CHECK(web_server_start());

    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));

    err = display_init(bus_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "OLED did not respond: %s", esp_err_to_name(err));
        return;
    }

    err = aht10_init(bus_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "AHT10 did not respond during initialization: %s", esp_err_to_name(err));
    }

    while (true)
    {
        float temperature_c;
        float humidity_percent;
        err = aht10_read(&temperature_c, &humidity_percent);

        if (err == ESP_OK)
        {
            humidifier_set_sensor_reading(temperature_c, humidity_percent, true);
            ESP_LOGI(TAG, "Temperature: %.1f C | Humidity: %.1f %%",
                     temperature_c, humidity_percent);
            err = display_update(temperature_c, humidity_percent, true);
        }
        else
        {
            humidifier_set_sensor_reading(0.0f, 0.0f, false);
            ESP_LOGW(TAG, "failed to read AHT10: %s", esp_err_to_name(err));
            err = display_update(0.0f, 0.0f, false);
        }

        if (err != ESP_OK)
        {
            ESP_LOGW(TAG, "failed to update OLED: %s", esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
