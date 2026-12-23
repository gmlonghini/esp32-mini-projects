#include "aht10.h"

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define AHT10_ADDRESS 0x38
#define AHT10_FREQUENCY_HZ 100000

static i2c_master_dev_handle_t aht10_handle;

static esp_err_t aht10_initialize(void)
{
    const uint8_t command[] = {0xE1, 0x08, 0x00};
    esp_err_t err = i2c_master_transmit(aht10_handle, command, sizeof(command), -1);
    if (err == ESP_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return err;
}

esp_err_t aht10_init(i2c_master_bus_handle_t bus_handle)
{
    const i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AHT10_ADDRESS,
        .scl_speed_hz = AHT10_FREQUENCY_HZ,
    };

    esp_err_t err = i2c_master_bus_add_device(bus_handle, &config, &aht10_handle);
    if (err != ESP_OK)
    {
        return err;
    }

    return aht10_initialize();
}

esp_err_t aht10_read(float *temperature_c, float *humidity_percent)
{
    const uint8_t trigger[] = {0xAC, 0x33, 0x00};
    uint8_t data[6] = {0};

    esp_err_t err = i2c_master_transmit(aht10_handle, trigger, sizeof(trigger), -1);
    if (err != ESP_OK)
    {
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(80));
    err = i2c_master_receive(aht10_handle, data, sizeof(data), -1);
    if (err != ESP_OK)
    {
        return err;
    }
    if ((data[0] & 0x80) != 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    const uint32_t raw_humidity = ((uint32_t)data[1] << 12) |
                                  ((uint32_t)data[2] << 4) |
                                  (data[3] >> 4);
    const uint32_t raw_temperature = (((uint32_t)data[3] & 0x0F) << 16) |
                                     ((uint32_t)data[4] << 8) |
                                     data[5];

    *humidity_percent = (raw_humidity * 100.0f) / 1048576.0f;
    *temperature_c = (raw_temperature * 200.0f) / 1048576.0f - 50.0f;
    return ESP_OK;
}
