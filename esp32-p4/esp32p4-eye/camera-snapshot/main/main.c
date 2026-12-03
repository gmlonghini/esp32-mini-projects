#include "bsp/esp32_p4_eye.h"
#include "camera.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BUTTON_GPIO GPIO_NUM_3
#define BUTTON_DEBOUNCE_US 50000
#define DISPLAY_H_RES BSP_LCD_H_RES
#define DISPLAY_V_RES BSP_LCD_V_RES

static const char *TAG = "camera_snapshot";
static esp_lcd_panel_handle_t lcd_panel;
static uint16_t *image_buffer;

static void button_setup(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
}

static bool button_pressed(void)
{
    static bool initialized;
    static bool last_sample;
    static bool stable_pressed;
    static int64_t last_change_time;

    const bool sample_pressed = gpio_get_level(BUTTON_GPIO) == 0;
    const int64_t now = esp_timer_get_time();

    if (!initialized)
    {
        initialized = true;
        last_sample = sample_pressed;
        stable_pressed = sample_pressed;
        last_change_time = now;
        return false;
    }

    if (sample_pressed != last_sample)
    {
        last_sample = sample_pressed;
        last_change_time = now;
    }

    if (last_sample != stable_pressed && now - last_change_time >= BUTTON_DEBOUNCE_US)
    {
        stable_pressed = last_sample;
        return stable_pressed;
    }

    return false;
}

static void display_init(void)
{
    const bsp_display_config_t display_config = {
        .max_transfer_sz = DISPLAY_H_RES * DISPLAY_V_RES * sizeof(uint16_t),
    };
    esp_lcd_panel_io_handle_t lcd_io;

    ESP_ERROR_CHECK(bsp_display_new(&display_config, &lcd_panel, &lcd_io));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(lcd_panel, true));
    ESP_ERROR_CHECK(bsp_display_backlight_on());

    image_buffer = heap_caps_calloc(
        DISPLAY_H_RES * DISPLAY_V_RES,
        sizeof(uint16_t),
        MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    if (image_buffer == NULL)
    {
        image_buffer = heap_caps_calloc(
            DISPLAY_H_RES * DISPLAY_V_RES,
            sizeof(uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_CACHE_ALIGNED | MALLOC_CAP_8BIT);
    }
    ESP_ERROR_CHECK(image_buffer != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

static void display_image(void)
{
    for (size_t i = 0; i < DISPLAY_H_RES * DISPLAY_V_RES; ++i)
    {
        image_buffer[i] = __builtin_bswap16(image_buffer[i]);
    }

    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(
        lcd_panel, 0, 0, DISPLAY_H_RES, DISPLAY_V_RES, image_buffer));
}

void app_main(void)
{
    display_init();
    button_setup();

    if (camera_init() != ESP_OK)
    {
        ESP_LOGE(TAG, "Camera initialization failed");
        return;
    }

    while (true)
    {
        if (button_pressed())
        {
            ESP_LOGI(TAG, "Button pressed, capturing photo");

            if (camera_capture_rgb565(image_buffer, DISPLAY_H_RES, DISPLAY_V_RES) == ESP_OK)
            {
                display_image();
                ESP_LOGI(TAG, "Photo displayed on LCD");
            }
            else
            {
                ESP_LOGE(TAG, "Photo capture failed");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
