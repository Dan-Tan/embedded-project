#include "esp_err.h"
#include "esp_wifi_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "lwip/err.h"
#include "lwip/sys.h"

#include <string.h>

#include "wifi_controller.h"
#include "storage.h"

#define CORRUPT_CHECK(x) heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true); ESP_LOGI(TAG, x)

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

#define MAX_RECONNECTION_ATTEMPTS 16

static EventGroupHandle_t wifi_event_handle;

static uint32_t reconnect_attempts = 0;

static const char *TAG = "WIFI CONNECTION";

static void wifi_handle_ip(ip_event_got_ip_t *event)
{
	xEventGroupSetBits(wifi_event_handle, WIFI_CONNECTED_BIT);
	ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
	reconnect_attempts = 0;
	webserver_handle_connect();
};

static void wifi_connect()
{
	esp_wifi_connect();
	reconnect_attempts++;
}

static void wifi_handle_disconnect()
{
	webserver_handle_disconnect();
	if (reconnect_attempts < MAX_RECONNECTION_ATTEMPTS) {
		wifi_connect();
		return;
	}
	ESP_LOGE(TAG, "Failed to reconnect to AP %d times.",
		 MAX_RECONNECTION_ATTEMPTS);
	xEventGroupSetBits(wifi_event_handle, WIFI_FAIL_BIT);
};

//static void wifi_handle_ip_change() {
//
//};
//
//static void wifi_deinit() {
//
//};

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
			       int32_t event_id, void *event_data)
{
	if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
		wifi_connect();
	} else if (event_base == WIFI_EVENT &&
		   event_id == WIFI_EVENT_STA_DISCONNECTED) {
		wifi_handle_disconnect();
	} else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
		wifi_handle_ip((ip_event_got_ip_t *)event_data);
	}
}

esp_err_t wifi_app_start(const char *ssid, const char *password,
			 const filelist *audio_files)
{
	ESP_ERROR_CHECK(nvs_flash_init());
	wifi_event_handle = xEventGroupCreate();

	ESP_ERROR_CHECK(esp_netif_init());
	ESP_ERROR_CHECK(esp_event_loop_create_default());

	esp_netif_create_default_wifi_sta();

	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
	ESP_ERROR_CHECK(esp_wifi_init(&cfg));

	esp_event_handler_instance_t instance_any_id;
	esp_event_handler_instance_t instance_got_ip;

	ESP_ERROR_CHECK(esp_event_handler_instance_register(
		WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL,
		&instance_any_id));
	ESP_ERROR_CHECK(esp_event_handler_instance_register(
		IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL,
		&instance_got_ip));

	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	wifi_config_t wifi_config = {
            .sta = {
                .ssid = "",
                .password = "",
                .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
            },
        };

        memset(wifi_config.sta.ssid, 0, strlen(ssid) + 1);
        memset(wifi_config.sta.password, 0, strlen(password) + 1);
        strncpy((char *)wifi_config.sta.ssid, ssid, strlen(ssid) + 1);
        strncpy((char *)wifi_config.sta.password, password, strlen(password) + 1);
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);

	ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
	ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
	ESP_ERROR_CHECK(esp_wifi_start());

	ESP_LOGI(TAG, "wifi_init_sta finished.");

	/* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	ESP_LOGI(TAG, "Here54");
	EventBits_t bits = xEventGroupWaitBits(
		wifi_event_handle, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT, pdFALSE,
		pdFALSE, portMAX_DELAY);
	heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);

	/* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
	if (bits & WIFI_CONNECTED_BIT) {
		heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
		ESP_LOGE(TAG, "connected to ap SSID:%s password:%s",
			 (char *)wifi_config.sta.ssid,
			 wifi_config.sta.password);
		ESP_LOGI(TAG, "Here");
		heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
                CORRUPT_CHECK("Before audio list");
		set_audio_filelist(audio_files);
                CORRUPT_CHECK("Before home");
		init_home_page_lock();
                CORRUPT_CHECK("After home");
		heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true);
	} else if (bits & WIFI_FAIL_BIT) {
		ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s", ssid,
			 password);
	} else {
		ESP_LOGE(TAG, "UNEXPECTED EVENT");
	}
	return ESP_OK;
}
