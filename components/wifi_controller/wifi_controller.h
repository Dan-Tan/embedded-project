#ifndef _WIFI_CONTROLLER_H_
#define _WIFI_CONTROLLER_H_

#include "storage.h"

void webserver_handle_disconnect();
void webserver_handle_connect();
void set_audio_filelist(const filelist *audio_files);
void init_home_page_lock();

#endif
