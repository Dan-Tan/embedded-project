#ifndef _CONNECT_H_
#define _CONNECT_H_

#include "esp_err.h"
#include "storage.h"

esp_err_t wifi_app_start(const char* ssid, const char* password, const filelist *audio_files);

#endif
