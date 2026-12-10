#include "http_client.h"

#include <string.h>

#include "esp_http_client.h"
#include "esp_log.h"

#define HTTP_SERVER_BASE_URL "http://192.168.0.7:8000"
#define HTTP_DISPENSE_URL HTTP_SERVER_BASE_URL "/api/drink"
#define HTTP_CONFIG_URL HTTP_SERVER_BASE_URL "/api/config"

static const char *TAG = "http_client";
static esp_http_client_handle_t s_http_client;

typedef struct
{
    char body[256];
    size_t length;
} http_response_t;

static esp_err_t http_event_handler(esp_http_client_event_t *event)
{
    http_response_t *response = (http_response_t *)event->user_data;

    if (response != NULL && event->event_id == HTTP_EVENT_ON_DATA)
    {
        const size_t available = sizeof(response->body) - response->length - 1;
        const size_t copy_length = event->data_len < available
                                       ? event->data_len
                                       : available;

        if (copy_length > 0)
        {
            memcpy(response->body + response->length,
                   event->data,
                   copy_length);
            response->length += copy_length;
            response->body[response->length] = '\0';
        }
    }

    return ESP_OK;
}

static esp_err_t http_get(const char *url,
                          http_response_t *response,
                          int *status_code)
{
    ESP_ERROR_CHECK(esp_http_client_set_url(s_http_client, url));
    ESP_ERROR_CHECK(esp_http_client_set_user_data(s_http_client, response));

    const esp_err_t request_result = esp_http_client_perform(s_http_client);
    if (request_result != ESP_OK)
    {
        ESP_LOGW(TAG, "Failed to query server: %s",
                 esp_err_to_name(request_result));
        return request_result;
    }

    *status_code = esp_http_client_get_status_code(s_http_client);
    if (*status_code != 200)
    {
        ESP_LOGW(TAG, "Server responded with HTTP %d", *status_code);
        return ESP_ERR_HTTP_BASE + *status_code;
    }

    return ESP_OK;
}

esp_err_t http_client_init(void)
{
    const esp_http_client_config_t config = {
        .url = HTTP_SERVER_BASE_URL,
        .method = HTTP_METHOD_GET,
        .timeout_ms = 3000,
        .event_handler = http_event_handler,
    };

    s_http_client = esp_http_client_init(&config);
    if (s_http_client == NULL)
    {
        ESP_LOGE(TAG, "Failed to create the HTTP client");
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t http_client_poll(http_client_poll_result_t *result)
{
    if (s_http_client == NULL || result == NULL)
    {
        ESP_LOGE(TAG, "HTTP client not initialized or invalid result");
        return ESP_ERR_INVALID_ARG;
    }

    memset(result, 0, sizeof(*result));

    http_response_t response = {0};
    int status_code = 0;
    if (http_get(HTTP_DISPENSE_URL, &response, &status_code) != ESP_OK)
    {
        return ESP_FAIL;
    }

    result->dispense = strstr(response.body, "\"dispense\":true") != NULL;

    if (result->dispense)
    {
        const char *value = strstr(response.body, "\"name\":\"");
        if (value != NULL)
        {
            value += strlen("\"name\":\"");
            const char *end = strchr(value, '"');
            if (end != NULL)
            {
                const size_t length = (size_t)(end - value);
                const size_t copy_length = length < sizeof(result->name) - 1
                                               ? length
                                               : sizeof(result->name) - 1;
                memcpy(result->name, value, copy_length);
                result->name[copy_length] = '\0';
            }
        }
    }

    return ESP_OK;
}

esp_err_t http_client_get_qr_url(char *url, size_t url_size)
{
    if (s_http_client == NULL || url == NULL || url_size == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    http_response_t response = {0};
    int status_code = 0;
    esp_err_t result = http_get(HTTP_CONFIG_URL, &response, &status_code);
    if (result != ESP_OK)
    {
        return result;
    }

    const char *value = strstr(response.body, "\"form_url\":\"");
    if (value == NULL)
    {
        ESP_LOGW(TAG, "Configuration response missing form_url");
        return ESP_ERR_INVALID_RESPONSE;
    }

    value += strlen("\"form_url\":\"");
    const char *end = strchr(value, '"');
    if (end == NULL)
    {
        return ESP_ERR_INVALID_RESPONSE;
    }

    const size_t length = (size_t)(end - value);
    if (length >= url_size)
    {
        return ESP_ERR_INVALID_SIZE;
    }

    memcpy(url, value, length);
    url[length] = '\0';
    return ESP_OK;
}
