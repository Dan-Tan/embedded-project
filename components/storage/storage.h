#ifndef _STORAGE_H
#define _STORAGE_H

#include "esp_err.h"

#define MOUNT_POINT            "/sd"

#define CONFIG_FILE            "/config.txt"
// SPI pins for SD card
#define PIN_NUM_MISO            19    // Master In Slave Out
#define PIN_NUM_MOSI            15    // Master Out Slave In
#define PIN_NUM_CLK             14    // Clock
#define PIN_NUM_CS              13    // Child Select

#define SPI_DMA_CHAN            host->slot

esp_err_t set_up_storage();

void shut_down_storage();

typedef struct {
    char** filepaths;
    char* base_path;
    uint32_t len;
} filelist;

typedef struct {
    char* ssid;
    char* password;
} wifi_credentials;

typedef struct {
    wifi_credentials wifi_conf;
    char* audio_directory;
    uint32_t detection_wait_time_minutes;
    char* detection_audio_filepath;
} app_configuration;

app_configuration* get_app_config(const char* config_path);

filelist *get_dir_files(const char* dir_path);

filelist* copy_filelist(const filelist* files);

void free_filelist(filelist *files);

void free_app_config(app_configuration *config);

char* get_full_filepath(const filelist *files, const uint32_t file_idx);

#endif
