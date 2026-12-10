#ifndef UI_H
#define UI_H

#include "esp_err.h"
#include "st7789.h"

esp_err_t ui_init(const st7789_config_t *display_config, const char *qr_url);
esp_err_t ui_start(void);

void ui_show_qr(void);
void ui_show_preparing(void);
void ui_show_success(const char *name);

#endif // UI_H
