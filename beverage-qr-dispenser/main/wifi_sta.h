#ifndef WIFI_STA_H
#define WIFI_STA_H

#include <stdbool.h>

void wifi_station_init(const char *wifi_ssid, const char *wifi_password);
bool wifi_station_is_connected(void);

#endif // WIFI_STA_H
