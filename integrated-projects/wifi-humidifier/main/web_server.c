#include "web_server.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "esp_http_server.h"
#include "esp_log.h"
#include "humidifier.h"

static const char *TAG = "web_server";

extern const uint8_t web_index_html_start[] asm("_binary_index_html_start");
extern const uint8_t web_index_html_end[] asm("_binary_index_html_end");
extern const uint8_t web_style_css_start[] asm("_binary_style_css_start");
extern const uint8_t web_style_css_end[] asm("_binary_style_css_end");

static void set_no_cache(httpd_req_t *request)
{
    httpd_resp_set_hdr(request, "Cache-Control", "no-store, no-cache, must-revalidate");
}

static esp_err_t send_json_error(httpd_req_t *request, httpd_err_code_t code, const char *message)
{
    char body[160];
    snprintf(body, sizeof(body), "{\"ok\":false,\"error\":\"%s\"}", message);
    httpd_resp_set_status(request, code == HTTPD_400_BAD_REQUEST ? "400 Bad Request" : "500 Internal Server Error");
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t index_handler(httpd_req_t *request)
{
    set_no_cache(request);
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, (const char *)web_index_html_start,
                           web_index_html_end - web_index_html_start);
}

static esp_err_t style_handler(httpd_req_t *request)
{
    set_no_cache(request);
    httpd_resp_set_type(request, "text/css; charset=utf-8");
    return httpd_resp_send(request, (const char *)web_style_css_start,
                           web_style_css_end - web_style_css_start);
}

static const char *mode_text(humidifier_mode_t mode)
{
    switch (mode)
    {
    case HUMIDIFIER_MODE_TIMED: return "timed";
    case HUMIDIFIER_MODE_AUTOMATIC: return "automatic";
    default: return "manual";
    }
}

static esp_err_t status_handler(httpd_req_t *request)
{
    humidifier_status_t status;
    if (humidifier_get_status(&status) != ESP_OK)
    {
        return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "controlador indisponivel");
    }

    char body[512];
    snprintf(body, sizeof(body),
             "{\"ok\":true,\"mode\":\"%s\",\"manual_on\":%s,\"relay_on\":%s,"
             "\"sensor_valid\":%s,\"temperature_c\":%.2f,\"humidity_percent\":%.2f,"
             "\"on_seconds\":%lu,\"off_seconds\":%lu,\"target_humidity\":%.1f,"
             "\"saturation_seconds\":%lu,\"timed_remaining_seconds\":%lu}",
             mode_text(status.config.mode), status.config.manual_on ? "true" : "false",
             status.relay_on ? "true" : "false", status.sensor_valid ? "true" : "false",
             status.temperature_c, status.humidity_percent,
             (unsigned long)status.config.on_seconds, (unsigned long)status.config.off_seconds,
             status.config.target_humidity, (unsigned long)status.config.saturation_seconds,
             (unsigned long)status.timed_remaining_seconds);
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, body, HTTPD_RESP_USE_STRLEN);
}

static bool get_param(const char *body, const char *name, char *value, size_t value_size)
{
    return httpd_query_key_value(body, name, value, value_size) == ESP_OK;
}

static bool parse_uint_param(const char *body, const char *name, uint32_t *result)
{
    char value[16];
    if (!get_param(body, name, value, sizeof(value))) return false;
    char *end = NULL;
    errno = 0;
    unsigned long parsed = strtoul(value, &end, 10);
    if (errno != 0 || end == value || *end != '\0' || parsed > UINT32_MAX) return false;
    *result = (uint32_t)parsed;
    return true;
}

static bool parse_float_param(const char *body, const char *name, float *result)
{
    char value[24];
    if (!get_param(body, name, value, sizeof(value))) return false;
    char *end = NULL;
    errno = 0;
    float parsed = strtof(value, &end);
    if (errno != 0 || end == value || *end != '\0' || !isfinite(parsed)) return false;
    *result = parsed;
    return true;
}

static esp_err_t config_handler(httpd_req_t *request)
{
    char body[512];
    if (request->content_len == 0 || request->content_len >= sizeof(body))
    {
        return send_json_error(request, HTTPD_400_BAD_REQUEST, "requisicao invalida");
    }
    size_t received_total = 0;
    while (received_total < request->content_len)
    {
        int received = httpd_req_recv(request, body + received_total,
                                      request->content_len - received_total);
        if (received <= 0)
        {
            return send_json_error(request, HTTPD_400_BAD_REQUEST, "nao foi possivel ler a requisicao");
        }
        received_total += (size_t)received;
    }
    body[received_total] = '\0';

    char mode[16];
    if (!get_param(body, "mode", mode, sizeof(mode)))
    {
        return send_json_error(request, HTTPD_400_BAD_REQUEST, "modo ausente");
    }

    humidifier_config_t config;
    if (humidifier_get_config(&config) != ESP_OK)
    {
        return send_json_error(request, HTTPD_500_INTERNAL_SERVER_ERROR, "controlador indisponivel");
    }

    if (strcmp(mode, "manual") == 0) config.mode = HUMIDIFIER_MODE_MANUAL;
    else if (strcmp(mode, "timed") == 0) config.mode = HUMIDIFIER_MODE_TIMED;
    else if (strcmp(mode, "automatic") == 0) config.mode = HUMIDIFIER_MODE_AUTOMATIC;
    else return send_json_error(request, HTTPD_400_BAD_REQUEST, "modo invalido");

    char manual_on[8];
    if (get_param(body, "manual_on", manual_on, sizeof(manual_on)))
    {
        config.manual_on = strcmp(manual_on, "1") == 0 || strcmp(manual_on, "true") == 0;
    }
    if (!parse_uint_param(body, "on_seconds", &config.on_seconds) ||
        !parse_uint_param(body, "off_seconds", &config.off_seconds) ||
        !parse_uint_param(body, "saturation_seconds", &config.saturation_seconds) ||
        !parse_float_param(body, "target_humidity", &config.target_humidity))
    {
        return send_json_error(request, HTTPD_400_BAD_REQUEST, "parametros invalidos");
    }

    esp_err_t err = humidifier_apply_config(&config);
    if (err != ESP_OK)
    {
        return send_json_error(request, HTTPD_400_BAD_REQUEST, "valores fora dos limites");
    }
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
}

esp_err_t web_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    httpd_handle_t server = NULL;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK)
    {
        return err;
    }

    const httpd_uri_t index_uri = {.uri = "/", .method = HTTP_GET, .handler = index_handler};
    const httpd_uri_t style_uri = {.uri = "/style.css", .method = HTTP_GET, .handler = style_handler};
    const httpd_uri_t status_uri = {.uri = "/api/status", .method = HTTP_GET, .handler = status_handler};
    const httpd_uri_t config_uri = {.uri = "/api/config", .method = HTTP_POST, .handler = config_handler};
    httpd_register_uri_handler(server, &index_uri);
    httpd_register_uri_handler(server, &style_uri);
    httpd_register_uri_handler(server, &status_uri);
    httpd_register_uri_handler(server, &config_uri);
    ESP_LOGI(TAG, "web page available at http://192.168.4.1/");
    return ESP_OK;
}
