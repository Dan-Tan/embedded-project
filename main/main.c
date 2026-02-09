#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/unistd.h>
#include "driver/i2c.h" // Add this include for I2C functions and types

// Logging/Error includes
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

// SD card includes
#include "driver/adc.h"
#include "esp_adc_cal.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/FreeRTOSConfig.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "hal/adc_types.h"
#include "sdkconfig.h"

#include "audio.h"

#include "voltage.h"
#include "voltage_types.h"

#include "connect.h"

static const struct aud_i2s_config_t audio_conf = { .lrc_gpio = 26,
						    .bclk_gpio = 25,
						    .dout_gpio = 23,
						    .din_gpio = (-1) };

static const struct voltage_read_config_t voltage_conf = {
	.channel = ADC_CHANNEL_6,
	.width = ADC_WIDTH_BIT_12,
	.atten = ADC_ATTEN_DB_12,
	.unit = ADC_UNIT_1,
	.div_coef = { .numerator = 2, .denominator = 1 },
	.default_vref = 3900,
	.n_samples = 64
};

#include "driver/gpio.h"

#include "audio.h"
#include "storage.h"
#include "ulp_controller.h"
#include "mmwave_sensor.h" // Include the new mmWave sensor header

#define GPIO_AUDIO_CONTROL 39

#define GPIO_INPUT_PIN_SEL \
	((1ULL << GPIO_RTC_SWITCH) | (1ULL << GPIO_AUDIO_CONTROL))

#define GPIO_PERIPHERAL_POWER 18
#define GPIO_OUTPUT_PIN_SEL (1ULL << GPIO_PERIPHERAL_POWER)

#define GPIO_PLAY_LED 22
#define GPIO_PLAY_LED_PIN_SEL (1ULL << GPIO_PLAY_LED)

const char *MAIN_TAG = "MAIN";

// Temporary I2C scanning function for debugging
static void i2c_scanner(void) {
    // Configure I2C
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = 21, // Use pin 21 for SDA
        .scl_io_num = 4,  // Use pin 4 for SCL
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    // Install driver, scan, then delete driver
    i2c_param_config(I2C_NUM_0, &conf);
    esp_err_t driver_install_ret = i2c_driver_install(I2C_NUM_0, conf.mode, 0, 0, 0);
    if (driver_install_ret != ESP_OK) {
        ESP_LOGE("I2C_SCANNER", "Failed to install I2C driver for scanning: %s", esp_err_to_name(driver_install_ret));
        return;
    }

    ESP_LOGI("I2C_SCANNER", "Scanning for I2C devices...");
    uint8_t address;
    int devices_found = 0;
    for (address = 1; address < 127; address++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (address << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 50 / portTICK_PERIOD_MS);
        i2c_cmd_link_delete(cmd);
        if (ret == ESP_OK) {
            ESP_LOGI("I2C_SCANNER", "Found device at address 0x%02X", address);
            devices_found++;
        }
    }
    ESP_LOGI("I2C_SCANNER", "Scan complete. Found %d devices.", devices_found);
    i2c_driver_delete(I2C_NUM_0);
}


static bool has_sd_card = true;
static bool alarm_played = false;
static TaskHandle_t *audio_handle = NULL;

enum { PLAYING = 0, PAUSED, NOT_PLAYING, UNKNOWN };

void monitor_audio_toggle(void *filename)
{
	uint32_t current_lvl = 0;
	uint32_t prev_lvl = 0;
	uint32_t audio_state = UNKNOWN;

	uint32_t count = 0;
	while (1) {
		current_lvl = gpio_get_level(GPIO_AUDIO_CONTROL);
		if ((prev_lvl == 1) && (current_lvl == 0)) {
			switch (count % 7) {
			case 0:
				aud_play_sine(1);
				break;
			case 1:
				aud_pause();
				break;
			case 2:
				aud_resume();
				break;
			case 3:
				aud_play_mp3(filename);
				break;
			case 4:
				aud_pause();
				break;
			case 5:
				aud_resume();
				break;
			case 6:
				aud_stop();
				break;
			}
			count++;
		}
		prev_lvl = current_lvl;
		vTaskDelay(10);
	}
	free(audio_handle);
	audio_handle = NULL;
}

bool check_mp3_suffix(char *filename)
{
	int counter = 0;
	while (*filename != '\0') {
		if (counter == 128) {
			return false;
		}
		filename++;
		counter++;
	}
	return *(filename - 4) == '.' && *(filename - 3) == 'm' &&
	       *(filename - 2) == 'p' && *(filename - 1) == '3';
}

void check_button_input(void *unused)
{
	uint32_t current_lvl = 0;
	uint32_t prev_lvl = 0;
	while (1) {
		current_lvl = gpio_get_level(GPIO_RTC_SWITCH);
		if ((prev_lvl == 1) && (current_lvl == 0)) {
			free(audio_handle);
			esp_sleep_enable_ext0_wakeup(GPIO_RTC_SWITCH, 1);
			shut_down_storage();
			esp_deep_sleep_start();
		}
		prev_lvl = current_lvl;
		vTaskDelay(10);
	}
}

void app_main(void)
{
	// Run the I2C scanner first for debugging
	i2c_scanner();

	ESP_LOGI(MAIN_TAG, "Configuring power button.");
	gpio_config_t power_io_conf = {};
	power_io_conf.intr_type = GPIO_INTR_DISABLE;
	power_io_conf.mode = GPIO_MODE_INPUT;
	power_io_conf.pin_bit_mask = GPIO_INPUT_PIN_SEL;
	power_io_conf.pull_down_en = 0;
	power_io_conf.pull_up_en = 0;

	gpio_config(&power_io_conf);

	ESP_LOGI(MAIN_TAG, "Configuring peripheral power switch.");
	gpio_config_t peripheral_io_conf = {};
	peripheral_io_conf.intr_type = GPIO_INTR_DISABLE;
	peripheral_io_conf.mode = GPIO_MODE_OUTPUT;
	peripheral_io_conf.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
	peripheral_io_conf.pull_down_en = 0;
	peripheral_io_conf.pull_up_en = 0;

	esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
	if (cause != ESP_SLEEP_WAKEUP_ULP) {
		ESP_LOGI(MAIN_TAG, "Not ULP wakeup, initializing ULP");
		//        init_ulp();
	}

	gpio_config(&power_io_conf);
	gpio_config(&peripheral_io_conf);
	gpio_set_level(GPIO_PERIPHERAL_POWER, 1);

    // Configure Play LED
    gpio_config_t play_led_conf = {};
    play_led_conf.intr_type = GPIO_INTR_DISABLE;
    play_led_conf.mode = GPIO_MODE_OUTPUT;
    play_led_conf.pin_bit_mask = GPIO_PLAY_LED_PIN_SEL;
    play_led_conf.pull_down_en = 0;
    play_led_conf.pull_up_en = 0;
    gpio_config(&play_led_conf);

	esp_err_t ret;

	ret = adc_config(&voltage_conf);
	if (ret != ESP_OK) {
		ESP_LOGE(
			MAIN_TAG,
			"Unable to configure battery voltage readings. Invalid "
			"configuration arguements.");
	}

	ESP_LOGI(MAIN_TAG, "Available Space after ADC config: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
	uint32_t voltage = 0;
	read_voltage(&voltage);
	ESP_LOGI(MAIN_TAG, "Current voltage: %d\n", voltage);

	ESP_LOGI(MAIN_TAG, "Available Space before audio init: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
	aud_err_t aud_err = aud_init(&audio_conf);
	ESP_LOGI(MAIN_TAG, "Available Space after audio init: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
	if (aud_err != AUD_OKAY) {
		ESP_LOGW(MAIN_TAG, "Failed to setup audio interface.");
	}
	ESP_LOGI(MAIN_TAG, "Available Space before storage setup: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));

	ret = set_up_storage();
	if (ret != ESP_OK) {
		ESP_LOGW(
			MAIN_TAG,
			"Failed to mount storage device. Continuing without storage...");
		has_sd_card = false;
	}
	ESP_LOGI(MAIN_TAG, "Available Space after storage setup: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));

    // Initialize mmWave sensor
    ret = mmwave_init();
    if (ret != ESP_OK) {
        ESP_LOGE(MAIN_TAG, "Failed to initialize mmWave sensor: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(MAIN_TAG, "mmWave sensor initialized successfully via I2C.");
    }
    ESP_LOGI(MAIN_TAG, "Available Space after mmWave sensor setup: %d",
         (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));

	int err_val = 0; // Renamed to avoid conflict with `ret`
	char *audio_filename = (char *)calloc(32, sizeof(char));
	strcpy(audio_filename, MOUNT_POINT "/");

	app_configuration *app_config = NULL;
	filelist *audio_files = NULL;

	if (has_sd_card) {
		FILE *config_file = fopen(MOUNT_POINT CONFIG_FILE, "r");
	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
		if (config_file == NULL) {
			ESP_LOGE(MAIN_TAG, "Failed to config file for reading");
		}
		fgets(audio_filename + strlen(audio_filename), 32, config_file);
		fclose(config_file);
	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);

		ESP_LOGI(MAIN_TAG, "Available Space before app config extraction: %d",
			 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
		app_config = get_app_config(MOUNT_POINT CONFIG_FILE);
	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
		ESP_LOGI(MAIN_TAG, "Available Space after app config extraction: %d",
			 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
		audio_files = get_dir_files(app_config->audio_directory);
	        heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
		ESP_LOGI(MAIN_TAG, "Available Space after audio files listing: %d",
			 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));

		if (!app_config) {
			ESP_LOGE(MAIN_TAG,
				 "Failed to extract app configuration.");
		};
		ESP_LOGI(MAIN_TAG, "Config File Read.");
		ESP_LOG_BUFFER_CHAR(MAIN_TAG, audio_filename, 32);
	}
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	ESP_LOGI(MAIN_TAG, "Available Space before WiFi app start: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));

	wifi_app_start(app_config->wifi_conf.ssid,
		       app_config->wifi_conf.password, audio_files);
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	free(audio_files);
	ESP_LOGI(MAIN_TAG, "Available Space after WiFi app start and audio_files free: %d",
		 (int)heap_caps_get_free_size(MALLOC_CAP_DEFAULT));
	audio_handle = malloc(sizeof(TaskHandle_t));

	ESP_LOGI(MAIN_TAG, "Starting deep sleep button listener.");
	TaskHandle_t button_handle = NULL;
	err_val = xTaskCreate(check_button_input, "Button checker", 2048, &err_val, 24, // Use err_val to avoid shadowing ret
			  &button_handle);
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	ESP_LOGI(MAIN_TAG, "Starting audio button listener.");
	TaskHandle_t audio_toggle = NULL;
	err_val = xTaskCreate(monitor_audio_toggle, "Audio Toggle checker", 2048,
			  audio_filename, 24, &audio_toggle);

        bool flashing = true;
	while (1) {
            heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
            if (aud_is_playing() && flashing) {
	        ESP_LOGI(MAIN_TAG, "Playing.");
                gpio_set_level(GPIO_PLAY_LED, 1);
                flashing = false;
            }
            else {
	        ESP_LOGI(MAIN_TAG, "Not playing.");
                gpio_set_level(GPIO_PLAY_LED, 0);
                flashing = true;
            }

            // Log mmWave sensor data
            bool is_present = mmwave_is_presence_detected();
            ESP_LOGI(MAIN_TAG, "mmWave Presence: %s", is_present ? "DETECTED" : "NOT DETECTED");


	    vTaskDelay(1000 / portTICK_RATE_MS);
	}
	free_filelist(audio_files);
        
        
}
