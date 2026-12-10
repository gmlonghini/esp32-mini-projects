#include "ui.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"

#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 320
#define SUCCESS_NAME_MAX_LENGTH 64

static const char *TAG = "ui";

typedef enum
{
    UI_STATE_QR,
    UI_STATE_PREPARING,
    UI_STATE_SUCCESS,
} ui_state_t;

static lv_obj_t *s_qr_code;
static lv_obj_t *s_qr_caption;
static lv_obj_t *s_preparing_panel;
static lv_obj_t *s_preparing_spinner;
static lv_obj_t *s_preparing_label;
static lv_obj_t *s_success_panel;
static lv_obj_t *s_success_icon;
static lv_obj_t *s_success_label;

static volatile ui_state_t s_requested_state = UI_STATE_QR;
static ui_state_t s_visible_state = UI_STATE_QR;
static char s_requested_name[SUCCESS_NAME_MAX_LENGTH];
static portMUX_TYPE s_state_lock = portMUX_INITIALIZER_UNLOCKED;

static void style_panel(lv_obj_t *panel)
{
    lv_obj_set_size(panel, 280, 170);
    lv_obj_center(panel);
    lv_obj_set_style_radius(panel, 18, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xD8E0EC), 0);
    lv_obj_set_style_pad_all(panel, 12, 0);
}

static void lvgl_tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(1);
}

static void lvgl_flush_cb(lv_display_t *display,
                          const lv_area_t *area,
                          uint8_t *px_map)
{
    const uint16_t x1 = area->x1;
    const uint16_t y1 = area->y1;
    const uint16_t x2 = area->x2;
    const uint16_t y2 = area->y2;

    const uint16_t width = x2 - x1 + 1;
    const uint16_t height = y2 - y1 + 1;

    st7789_set_window(x1, y1, x2, y2);
    st7789_push_color(px_map, width * height * 2);

    lv_display_flush_ready(display);
}

static void update_screen(void)
{
    ui_state_t requested_state;
    char requested_name[SUCCESS_NAME_MAX_LENGTH];

    taskENTER_CRITICAL(&s_state_lock);
    requested_state = s_requested_state;
    strlcpy(requested_name,
            s_requested_name,
            sizeof(requested_name));
    taskEXIT_CRITICAL(&s_state_lock);

    if (requested_state == s_visible_state)
    {
        return;
    }

    s_visible_state = requested_state;

    if (requested_state == UI_STATE_PREPARING)
    {
        lv_obj_add_flag(s_qr_code, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_qr_caption, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_success_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_preparing_panel, LV_OBJ_FLAG_HIDDEN);
    }
    else if (requested_state == UI_STATE_SUCCESS)
    {
        lv_obj_add_flag(s_qr_code, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_qr_caption, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_preparing_panel, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(s_success_label,
                              "Desfrute sua bebida, %s!",
                              requested_name[0] != '\0' ? requested_name : "cliente");
        lv_obj_clear_flag(s_success_panel, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_add_flag(s_preparing_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_success_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_qr_code, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_qr_caption, LV_OBJ_FLAG_HIDDEN);
    }
}

static void lvgl_task(void *arg)
{
    (void)arg;

    while (true)
    {
        update_screen();
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

esp_err_t ui_init(const st7789_config_t *display_config, const char *qr_url)
{
    if (display_config == NULL || qr_url == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    lv_init();

    const esp_timer_create_args_t lvgl_tick = {
        .callback = &lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t lvgl_timer;

    ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick, &lvgl_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_timer, 1000));

    st7789_init(display_config);
    st7789_set_rotation(1);

    lv_display_t *display = lv_display_create(DISPLAY_HEIGHT, DISPLAY_WIDTH);

    static lv_color_t display_buffer[DISPLAY_WIDTH * 32];
    lv_display_set_buffers(display,
                           display_buffer,
                           NULL,
                           sizeof(display_buffer),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, lvgl_flush_cb);

    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0xF5F7FB), 0);

    s_qr_caption = lv_label_create(lv_screen_active());
    lv_label_set_text(s_qr_caption, "Escaneie para se cadastrar");
    lv_obj_set_style_text_color(s_qr_caption, lv_color_hex(0x344054), 0);
    lv_obj_align(s_qr_caption, LV_ALIGN_TOP_MID, 0, 4);

    s_qr_code = lv_qrcode_create(lv_screen_active());
    lv_qrcode_set_size(s_qr_code, 190);
    lv_qrcode_set_dark_color(s_qr_code, lv_color_black());
    lv_qrcode_set_light_color(s_qr_code, lv_color_white());
    lv_qrcode_set_quiet_zone(s_qr_code, true);
    lv_qrcode_set_data(s_qr_code, qr_url);
    lv_obj_align(s_qr_code, LV_ALIGN_CENTER, 0, 15);

    s_preparing_panel = lv_obj_create(lv_screen_active());
    style_panel(s_preparing_panel);

    s_preparing_spinner = lv_spinner_create(s_preparing_panel);
    lv_obj_set_size(s_preparing_spinner, 52, 52);
    lv_obj_align(s_preparing_spinner, LV_ALIGN_TOP_MID, 0, 12);
    lv_spinner_set_anim_duration(s_preparing_spinner, 700);
    lv_spinner_set_arc_sweep(s_preparing_spinner, 280);

    s_preparing_label = lv_label_create(s_preparing_panel);
    lv_label_set_text(s_preparing_label, "Preparando sua bebida");
    lv_obj_set_width(s_preparing_label, 250);
    lv_obj_set_style_text_align(s_preparing_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_preparing_label, lv_color_hex(0x172B4D), 0);
    lv_obj_align(s_preparing_label, LV_ALIGN_CENTER, 0, 30);

    lv_obj_t *preparing_detail = lv_label_create(s_preparing_panel);
    lv_label_set_text(preparing_detail, "Aguarde um instante");
    lv_obj_set_style_text_color(preparing_detail, lv_color_hex(0x667085), 0);
    lv_obj_align(preparing_detail, LV_ALIGN_CENTER, 0, 58);
    lv_obj_add_flag(s_preparing_panel, LV_OBJ_FLAG_HIDDEN);

    s_success_panel = lv_obj_create(lv_screen_active());
    style_panel(s_success_panel);

    s_success_icon = lv_label_create(s_success_panel);
    lv_label_set_text(s_success_icon, LV_SYMBOL_OK);
    lv_obj_set_style_text_color(s_success_icon, lv_color_hex(0x16A34A), 0);
    lv_obj_align(s_success_icon, LV_ALIGN_TOP_MID, 0, 14);

    s_success_label = lv_label_create(s_success_panel);
    lv_label_set_text(s_success_label, "Desfrute sua bebida!");
    lv_label_set_long_mode(s_success_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_success_label, 250);
    lv_obj_set_style_text_align(s_success_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_success_label, lv_color_hex(0x172B4D), 0);
    lv_obj_align(s_success_label, LV_ALIGN_CENTER, 0, 28);

    lv_obj_add_flag(s_success_panel, LV_OBJ_FLAG_HIDDEN);

    ESP_LOGI(TAG, "LVGL interface initialized");
    return ESP_OK;
}

esp_err_t ui_start(void)
{
    if (xTaskCreate(lvgl_task, "lvgl_task", 8192, NULL, 5, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create the LVGL task");
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

void ui_show_qr(void)
{
    taskENTER_CRITICAL(&s_state_lock);
    s_requested_state = UI_STATE_QR;
    taskEXIT_CRITICAL(&s_state_lock);
}

void ui_show_preparing(void)
{
    taskENTER_CRITICAL(&s_state_lock);
    s_requested_state = UI_STATE_PREPARING;
    taskEXIT_CRITICAL(&s_state_lock);
}

void ui_show_success(const char *name)
{
    taskENTER_CRITICAL(&s_state_lock);
    strlcpy(s_requested_name,
            name != NULL ? name : "cliente",
            sizeof(s_requested_name));
    s_requested_state = UI_STATE_SUCCESS;
    taskEXIT_CRITICAL(&s_state_lock);
}
