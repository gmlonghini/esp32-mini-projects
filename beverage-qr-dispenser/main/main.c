#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "nvs_flash.h"

#include "st7789.h"
#include "http_client.h"
#include "ui.h"
#include "wifi_sta.h"

#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 320

#define PIN_MOSI 11
#define PIN_MISO -1
#define PIN_SCLK 12
#define PIN_CS 10
#define PIN_DC 9
#define PIN_RST 14

#define RELAY_GPIO GPIO_NUM_2
#define RELAY_ACTIVE_LEVEL 1
#define RELAY_DURATION_MS 5000

#define WIFI_SSID "WIFI_SSID"
#define WIFI_PASSWORD "WIFI_PWD"

static const char *TAG = "drink_control";

static void setup_gpio(void)
{
    const gpio_config_t gpio_config_settings = {
        .pin_bit_mask = 1ULL << RELAY_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&gpio_config_settings));

    ESP_ERROR_CHECK(gpio_dump_io_configuration(stdout, 1ULL << RELAY_GPIO));

    ESP_ERROR_CHECK(gpio_set_level(RELAY_GPIO, !RELAY_ACTIVE_LEVEL));
}

static void relay_set(bool enabled)
{
    const int level = enabled ? RELAY_ACTIVE_LEVEL : !RELAY_ACTIVE_LEVEL;
    ESP_ERROR_CHECK(gpio_set_level(RELAY_GPIO, level));
    ESP_LOGI(TAG, "Relay %s (GPIO%d=%d)",
             enabled ? "on" : "off",
             RELAY_GPIO,
             level);
}

static void drink_poll_task(void *arg)
{
    (void)arg;

    while (true)
    {
        if (!wifi_station_is_connected())
        {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        http_client_poll_result_t poll_result;
        if (http_client_poll(&poll_result) == ESP_OK && poll_result.dispense)
        {
            ui_show_preparing();
            relay_set(true);
            vTaskDelay(pdMS_TO_TICKS(RELAY_DURATION_MS));
            relay_set(false);

            ui_show_success(poll_result.name);
            vTaskDelay(pdMS_TO_TICKS(3000));
            ui_show_qr();
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    esp_err_t nvs_result = nvs_flash_init();
    if (nvs_result == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_result == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_result);

    wifi_station_init(WIFI_SSID, WIFI_PASSWORD);
    ESP_ERROR_CHECK(http_client_init());

    char qr_url[128];
    if (wifi_station_is_connected())
    {
        if (http_client_get_qr_url(qr_url, sizeof(qr_url)) == ESP_OK)
        {
            ESP_LOGI(TAG, "QR code URL retrieved from server: %s", qr_url);
        }
        else
        {
            ESP_LOGE(TAG, "Failed to retrieve the QR code URL");
            return;
        }
    }

    const st7789_config_t lcd_config = {
        .spi_host = SPI2_HOST,
        .pin_mosi = PIN_MOSI,
        .pin_miso = PIN_MISO,
        .pin_sclk = PIN_SCLK,
        .pin_cs = PIN_CS,
        .pin_dc = PIN_DC,
        .pin_rst = PIN_RST,
        .width = DISPLAY_WIDTH,
        .height = DISPLAY_HEIGHT,
        .colstart = 0,
        .rowstart = 0,
        .spi_clock_hz = 80 * 1000 * 1000,
    };

    ESP_ERROR_CHECK(ui_init(&lcd_config, qr_url));
    setup_gpio();
    ESP_ERROR_CHECK(ui_start());

    xTaskCreate(drink_poll_task, "drink_poll_task", 4096, NULL, 5, NULL);
}
