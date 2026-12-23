#include "display.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define OLED_ADDRESS 0x3C
#define OLED_FREQUENCY_HZ 100000
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_PAGES (OLED_HEIGHT / 8)

static i2c_master_dev_handle_t oled_handle;
static uint8_t oled_buffer[OLED_WIDTH * OLED_PAGES];

/* The small 5x7 font contains the characters used by the OLED messages. */
static const uint8_t glyph_space[5] = {0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t glyph_colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00};
static const uint8_t glyph_dot[5] = {0x00, 0x60, 0x60, 0x00, 0x00};
static const uint8_t glyph_percent[5] = {0x62, 0x64, 0x08, 0x13, 0x23};
static const uint8_t glyph_0[5] = {0x3E, 0x51, 0x49, 0x45, 0x3E};
static const uint8_t glyph_1[5] = {0x00, 0x42, 0x7F, 0x40, 0x00};
static const uint8_t glyph_2[5] = {0x42, 0x61, 0x51, 0x49, 0x46};
static const uint8_t glyph_3[5] = {0x21, 0x41, 0x45, 0x4B, 0x31};
static const uint8_t glyph_4[5] = {0x18, 0x14, 0x12, 0x7F, 0x10};
static const uint8_t glyph_5[5] = {0x27, 0x45, 0x45, 0x45, 0x39};
static const uint8_t glyph_6[5] = {0x3C, 0x4A, 0x49, 0x49, 0x30};
static const uint8_t glyph_7[5] = {0x01, 0x71, 0x09, 0x05, 0x03};
static const uint8_t glyph_8[5] = {0x36, 0x49, 0x49, 0x49, 0x36};
static const uint8_t glyph_9[5] = {0x06, 0x49, 0x49, 0x29, 0x1E};
static const uint8_t glyph_A[5] = {0x7E, 0x11, 0x11, 0x11, 0x7E};
static const uint8_t glyph_C[5] = {0x3E, 0x41, 0x41, 0x41, 0x22};
static const uint8_t glyph_H[5] = {0x7F, 0x08, 0x08, 0x08, 0x7F};
static const uint8_t glyph_I[5] = {0x00, 0x41, 0x7F, 0x41, 0x00};
static const uint8_t glyph_S[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
static const uint8_t glyph_T[5] = {0x01, 0x01, 0x7F, 0x01, 0x01};
static const uint8_t glyph_U[5] = {0x3F, 0x40, 0x40, 0x40, 0x3F};
static const uint8_t glyph_a[5] = {0x20, 0x54, 0x54, 0x54, 0x78};
static const uint8_t glyph_d[5] = {0x38, 0x44, 0x44, 0x28, 0x7F};
static const uint8_t glyph_e[5] = {0x38, 0x54, 0x54, 0x54, 0x18};
static const uint8_t glyph_i[5] = {0x00, 0x44, 0x7D, 0x40, 0x00};
static const uint8_t glyph_m[5] = {0x7C, 0x04, 0x18, 0x04, 0x78};
static const uint8_t glyph_n[5] = {0x7C, 0x08, 0x04, 0x04, 0x78};
static const uint8_t glyph_o[5] = {0x38, 0x44, 0x44, 0x44, 0x38};
static const uint8_t glyph_p[5] = {0x7C, 0x14, 0x14, 0x14, 0x08};
static const uint8_t glyph_r[5] = {0x7C, 0x08, 0x04, 0x04, 0x08};
static const uint8_t glyph_s[5] = {0x48, 0x54, 0x54, 0x54, 0x24};

static const uint8_t *get_glyph(char character)
{
    switch (character)
    {
    case ' ': return glyph_space;
    case ':': return glyph_colon;
    case '.': return glyph_dot;
    case '%': return glyph_percent;
    case '0': return glyph_0;
    case '1': return glyph_1;
    case '2': return glyph_2;
    case '3': return glyph_3;
    case '4': return glyph_4;
    case '5': return glyph_5;
    case '6': return glyph_6;
    case '7': return glyph_7;
    case '8': return glyph_8;
    case '9': return glyph_9;
    case 'A': return glyph_A;
    case 'C': return glyph_C;
    case 'H': return glyph_H;
    case 'I': return glyph_I;
    case 'S': return glyph_S;
    case 'T': return glyph_T;
    case 'U': return glyph_U;
    case 'a': return glyph_a;
    case 'd': return glyph_d;
    case 'e': return glyph_e;
    case 'i': return glyph_i;
    case 'm': return glyph_m;
    case 'n': return glyph_n;
    case 'o': return glyph_o;
    case 'p': return glyph_p;
    case 'r': return glyph_r;
    case 's': return glyph_s;
    default: return glyph_space;
    }
}

static esp_err_t oled_command(uint8_t command)
{
    const uint8_t packet[] = {0x00, command};
    return i2c_master_transmit(oled_handle, packet, sizeof(packet), -1);
}

static esp_err_t oled_command_list(const uint8_t *commands, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        esp_err_t err = oled_command(commands[i]);
        if (err != ESP_OK)
        {
            return err;
        }
    }
    return ESP_OK;
}

static esp_err_t oled_initialize(void)
{
    static const uint8_t init_commands[] = {
        0xAE,       /* Display off */
        0xD5, 0x80, /* Clock divide */
        0xA8, 0x3F, /* Multiplex for 64 rows */
        0xD3, 0x00, /* Display offset */
        0x40,       /* Start line */
        0x8D, 0x14, /* Charge pump */
        0x20, 0x00, /* Horizontal addressing */
        0xA1,       /* Segment remap */
        0xC8,       /* COM scan direction */
        0xDA, 0x12, /* COM pins */
        0x81, 0x7F, /* Contrast */
        0xD9, 0xF1, /* Pre-charge */
        0xDB, 0x40, /* VCOM detect */
        0xA4,       /* Resume RAM display */
        0xA6,       /* Normal display */
        0xAF,       /* Display on */
    };

    return oled_command_list(init_commands, sizeof(init_commands));
}

static void oled_clear(void)
{
    memset(oled_buffer, 0, sizeof(oled_buffer));
}

static void oled_draw_text(uint8_t x, uint8_t page, const char *text)
{
    while (*text != '\0' && x <= OLED_WIDTH - 6)
    {
        const uint8_t *glyph = get_glyph(*text++);
        for (uint8_t column = 0; column < 5; ++column)
        {
            oled_buffer[page * OLED_WIDTH + x + column] = glyph[column];
        }
        ++x;
        x += 5;
    }
}

static esp_err_t oled_refresh(void)
{
    uint8_t packet[OLED_WIDTH + 1];
    packet[0] = 0x40;

    for (uint8_t page = 0; page < OLED_PAGES; ++page)
    {
        const uint8_t page_commands[] = {0xB0 | page, 0x00, 0x10};
        esp_err_t err = oled_command_list(page_commands, sizeof(page_commands));
        if (err != ESP_OK)
        {
            return err;
        }

        memcpy(&packet[1], &oled_buffer[page * OLED_WIDTH], OLED_WIDTH);
        err = i2c_master_transmit(oled_handle, packet, sizeof(packet), -1);
        if (err != ESP_OK)
        {
            return err;
        }
    }

    return ESP_OK;
}

esp_err_t display_init(i2c_master_bus_handle_t bus_handle)
{
    const i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_ADDRESS,
        .scl_speed_hz = OLED_FREQUENCY_HZ,
    };

    esp_err_t err = i2c_master_bus_add_device(bus_handle, &config, &oled_handle);
    if (err != ESP_OK)
    {
        return err;
    }

    return oled_initialize();
}

esp_err_t display_update(float temperature_c, float humidity_percent, bool reading_valid)
{
    oled_clear();
    oled_draw_text(0, 0, "AHT10");

    if (reading_valid)
    {
        char temperature_text[32];
        char humidity_text[32];

        snprintf(temperature_text, sizeof(temperature_text), "Temp: %.1f C", temperature_c);
        snprintf(humidity_text, sizeof(humidity_text), "Umid: %.1f %%", humidity_percent);
        oled_draw_text(0, 2, temperature_text);
        oled_draw_text(0, 4, humidity_text);
    }
    else
    {
        oled_draw_text(0, 2, "Sem dados");
    }

    return oled_refresh();
}
