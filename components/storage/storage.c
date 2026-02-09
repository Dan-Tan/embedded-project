// Logging/Error includes
#include "esp_err.h"
#include "esp_log.h"

// File system includes
#include "esp_vfs_fat.h"

// SPI interface includes
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"

// SD Card command libraries
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"

#include "ini.h"

// std
#include <stdio.h>
#include <string.h>
#include <dirent.h>

#include "storage.h"

#define MAX_CONFIG_LINE_LENGTH 256

const char *SD_TAG = "SD Card";

static sdmmc_card_t *card = NULL;
static sdmmc_host_t *host = NULL;

esp_err_t set_up_storage()
{
	esp_err_t ret;

	// File system configuration
	esp_vfs_fat_sdmmc_mount_config_t mount_config = {
		.format_if_mount_failed = false, // Don't format card if failed
		.max_files = 5, // max number of open files
		.allocation_unit_size = 16 * 1024
	};

	ESP_LOGI(SD_TAG, "Initializing SD card");

	host = malloc(sizeof(sdmmc_host_t));
	*host = (sdmmc_host_t)SDSPI_HOST_DEFAULT();

	// SPI Interface configuration
	spi_bus_config_t bus_cfg = {
		.mosi_io_num = PIN_NUM_MOSI,
		.miso_io_num = PIN_NUM_MISO,
		.sclk_io_num = PIN_NUM_CLK,
		.quadwp_io_num = -1,
		.quadhd_io_num = -1,
		.max_transfer_sz = 4000,
	};
	ret = spi_bus_initialize(host->slot, &bus_cfg, SPI_DMA_CHAN);
	if (ret != ESP_OK) {
		ESP_LOGE(SD_TAG, "Failed to initialize bus.");
		return ret;
	}

	// This initializes the slot without card detect (CD) and write protect (WP) signals.
	// Modify slot_config.gpio_cd and slot_config.gpio_wp if your board has these signals.
	sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
	slot_config.gpio_cs = PIN_NUM_CS;
	slot_config.host_id = host->slot;

	ret = esp_vfs_fat_sdspi_mount(MOUNT_POINT, host, &slot_config,
				      &mount_config, &card);

	if (ret != ESP_OK) {
		if (ret == ESP_FAIL) {
			ESP_LOGE(
				SD_TAG,
				"Failed to mount filesystem. "
				"If you want the card to be formatted, set the EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option.");
		} else {
			ESP_LOGE(
				SD_TAG,
				"Failed to initialize the card (%s). "
				"Make sure SD card lines have pull-up resistors in place.",
				esp_err_to_name(ret));
		}
		return ret;
	}
	ESP_LOGI(SD_TAG, "Filesystem mounted");

	// Card has been initialized, print its properties
	sdmmc_card_print_info(stdout, card);
	return ESP_OK;
}

void shut_down_storage()
{
	// All done, unmount partition and disable SDMMC or SPI peripheral
	esp_vfs_fat_sdcard_unmount(MOUNT_POINT, card);
	ESP_LOGI(SD_TAG, "Card unmounted");

	//deinitialize the bus after all devices are removed
	spi_bus_free(host->slot);
	free(host);
	host = NULL;
}

char *add_mount_point(const char *filepath)
{
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	const size_t len = strlen(filepath);
	const size_t mount_len = strlen(MOUNT_POINT);
        const size_t new_len = len + mount_len + 2;
	char *new_path = (char *)malloc(new_len * sizeof(char));
        snprintf(new_path, new_len, "%s/%s", MOUNT_POINT, filepath);

	return new_path;
}

static int config_parser_handler(void *user, const char *section,
				 const char *name, const char *value)
{
	app_configuration *app_config = (app_configuration *)user;

#define MATCH(s, n) strcmp(section, s) == 0 && strcmp(name, n) == 0
	if (MATCH("WiFi AP Credentials", "ssid")) {
		app_config->wifi_conf.ssid = strdup(value);
	} else if (MATCH("WiFi AP Credentials", "password")) {
		app_config->wifi_conf.password = strdup(value);
	} else if (MATCH("Audio Configuration", "dir")) {
		app_config->audio_directory = add_mount_point(value);
	} else if (MATCH("Human Detection", "wait_time_minutes")) {
        app_config->detection_wait_time_minutes = atoi(value);
    } else if (MATCH("Human Detection", "audio_filepath")) {
        app_config->detection_audio_filepath = add_mount_point(value);
    }
	return 0;
}

app_configuration *get_app_config(const char *config_path)
{
	app_configuration *app_conf =
		(app_configuration *)malloc(sizeof(app_configuration));

	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	if (ini_parse(config_path, config_parser_handler, app_conf) < 0) {
		free(app_conf);
		return NULL;
	}
	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);

	return app_conf;
}

void free_filelist(filelist *files)
{
	for (int i = 0; i < files->len; i++) {
		free(files->filepaths[i]);
	}
	free(files->filepaths);
	free(files->base_path);
	free(files);
}

filelist *copy_filelist(const filelist *files)
{
	filelist *new_files = (filelist *)malloc(sizeof(filelist));
	if (!new_files) {
		return NULL;
	}
	new_files->base_path = strdup(files->base_path);
	if (!new_files->base_path) {
		free(new_files);
		return NULL;
	}
	new_files->filepaths = (char **)malloc(files->len * sizeof(char *));
	if (!new_files->filepaths) {
		free(new_files->base_path);
		free(new_files);
		return NULL;
	}

	for (int i = 0; i < files->len; i++) {
		new_files->filepaths[i] = strdup(files->filepaths[i]);
		if (!new_files->filepaths[i]) {
			new_files->len = i == 0 ? 0 : i - 1;
			free(new_files);
			new_files = NULL;
			break;
		}
	}
	new_files->len = files->len;

	return new_files;
}

char *get_full_filepath(const filelist *files, const uint32_t file_idx)
{
	uint32_t base_len = strlen(files->base_path);
	uint32_t new_len = base_len + strlen(files->filepaths[file_idx]) + 2;
	char *full_path = (char *)malloc(new_len * sizeof(char));
	if (!full_path) {
		return NULL;
	}
	full_path[new_len - 1] = '\0';
	strcpy(full_path, files->base_path);
	full_path[base_len] = '/';
	strcpy(full_path + base_len + 1, files->filepaths[file_idx]);
	return full_path;
}

filelist *get_dir_files(const char *dir_path)
{
	ESP_LOGI(SD_TAG, "Getting dir files");
	filelist *files = (filelist *)malloc(sizeof(filelist));
	files->base_path = strdup(dir_path);
	files->len = 0;
	files->filepaths = NULL;

	DIR *dir;
	struct dirent *dir_ent;

	uint32_t n_files = 0;
	dir = opendir(dir_path);
	if (!dir) {
		return files;
	}
	while ((dir_ent = readdir(dir)) != NULL) {
		if (dir_ent->d_type == DT_REG) {
			n_files++;
		}
	}

	files->len = n_files;
	files->filepaths = (char **)malloc(n_files * sizeof(char *));

	rewinddir(dir);
	n_files = 0;
	while ((dir_ent = readdir(dir)) != NULL) {
		if (dir_ent->d_type == DT_REG) {
			files->filepaths[n_files] = strdup(dir_ent->d_name);
			n_files++;
		}
	}

	return files;
}

void free_app_config(app_configuration *config)
{
    if (config) {
        if (config->wifi_conf.ssid) {
            free(config->wifi_conf.ssid);
        }
        if (config->wifi_conf.password) {
            free(config->wifi_conf.password);
        }
        if (config->audio_directory) {
            free(config->audio_directory);
        }
        if (config->detection_audio_filepath) {
            free(config->detection_audio_filepath);
        }
        free(config);
    }
}

