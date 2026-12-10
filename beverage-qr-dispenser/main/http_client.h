#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef struct
{
    bool dispense;
    char name[64];
} http_client_poll_result_t;

esp_err_t http_client_init(void);
esp_err_t http_client_poll(http_client_poll_result_t *result);
esp_err_t http_client_get_qr_url(char *url, size_t url_size);

#endif // HTTP_CLIENT_H
