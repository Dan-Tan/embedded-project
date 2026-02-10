// wifi controller

#include "audio.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "freertos/projdefs.h"
#include "wifi_controller.h"
#include "connect.h"
#include "storage.h"

#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_eth.h"

#include "lwip/err.h" //light weight ip packets error handling
#include "lwip/sys.h" //system applications for light weight ip apps

#include <esp_http_server.h>
#include "voltage.h"

#define CORRUPT_CHECK(x) heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true); ESP_LOGI(TAG, x)

static const char *TAG = "WIFI CONTROLLER";
static httpd_handle_t server = NULL;
static filelist* audio_files;
static bool is_webserver_initialized = false;

static SemaphoreHandle_t home_page_lock;

/* Defines the html in char *
 * const char* failed_to_play_webpage
 * char *home_webpage*/
#include "webpages.h"

static void clone_home_webpage_to_ram(void) {
    ESP_LOGI(TAG, "Cloning home webpage to RAM");
    // Add extra space for dynamic content. 256 bytes should be plenty.
    char *new_home_webpage = malloc(strlen(home_webpage) + 256);
    if (new_home_webpage) {
        strcpy(new_home_webpage, home_webpage);
        home_webpage = new_home_webpage; // home_webpage now points to the buffer in RAM
    } else {
        ESP_LOGE(TAG, "Failed to allocate memory for home page!");
    }
}

static esp_err_t _call_audio_play(const uint32_t aud_idx) {
    char *mp3_filename = get_full_filepath(audio_files, aud_idx);
    aud_err_t err = aud_play_mp3(mp3_filename);
    free(mp3_filename);
    if (err == AUD_OKAY) {
        return ESP_OK;
    }
    else {
        return ESP_ERR_TIMEOUT;
    }
}

esp_err_t update_battery_voltage() {
    char val_buffer[14] = {0};
    int val_len = 0;

    uint32_t voltage = 0;
    read_voltage(&voltage);
    static const char* voltage_id = "id=\"BATTERY VOLTAGE\"";
    char* insert_loc = strstr(home_webpage, voltage_id);
    insert_loc = insert_loc + strlen(voltage_id) + 2;
    sprintf(val_buffer, "%u V", voltage);
    val_len = strlen(val_buffer);
    strcpy(insert_loc, val_buffer);
    insert_loc[val_len] = ' ';

    return ESP_OK;
}

esp_err_t update_heap_information() {
    multi_heap_info_t heap_info;
    heap_caps_get_info(&heap_info, MALLOC_CAP_DEFAULT);
    char val_buffer[14] = {0};
    int val_len = 0;

    static const char* heap_mem_id = "id=\"HEAP MEMORY\"";
    char* insert_loc = strstr(home_webpage, heap_mem_id);
    insert_loc = insert_loc + strlen(heap_mem_id) + 2;
    sprintf(val_buffer, "%d B", (int) heap_info.total_free_bytes);
    val_len = strlen(val_buffer);
    strcpy(insert_loc, val_buffer);
    insert_loc[val_len] = ' ';

    static const char* heap_largest_free_id = "id=\"HEAP LARGE BLOCK\"";
    insert_loc = strstr(home_webpage, heap_largest_free_id) + strlen(heap_largest_free_id) + 2;
    sprintf(val_buffer, "%d B", (int) heap_info.largest_free_block);
    val_len = strlen(val_buffer);
    strcpy(insert_loc, val_buffer);
    insert_loc[val_len] = ' ';

    static const char* heap_integrity_id = "id=\"HEAP CORRUPTION\"";
    insert_loc = strstr(home_webpage, heap_integrity_id) + strlen(heap_integrity_id) + 2;
    if (heap_caps_check_integrity_all(false)) {
        strcpy(insert_loc, "No Corruption");
        insert_loc[strlen("No Corruption")] = ' ';
    }
    else {
        strcpy(insert_loc, "Corrupted");
        insert_loc[strlen("Corrupted")] = ' ';
    }

    return ESP_OK;
}

esp_err_t update_home_webpage() {
    if (xSemaphoreTake(home_page_lock, 0)) {
        update_battery_voltage();
        update_heap_information();
        xSemaphoreGive(home_page_lock);
    } 
    else {
        vTaskDelay(pdMS_TO_TICKS(100));
        // another task is updating, wait a bit and use already updated
        return ESP_FAIL;
    }
    return ESP_OK;
}


/* An HTTP GET handler */
static esp_err_t hello_get_handler(httpd_req_t *req)
{
    char*  buf;
    size_t buf_len;

    /* Get header value string length and allocate memory for length + 1,
     * extra byte for null termination */
    buf_len = httpd_req_get_hdr_value_len(req, "Host") + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        /* Copy null terminated value string into buffer */
        if (httpd_req_get_hdr_value_str(req, "Host", buf, buf_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found header => Host: %s", buf);
        }
        free(buf);
    }

    buf_len = httpd_req_get_hdr_value_len(req, "Test-Header-2") + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_hdr_value_str(req, "Test-Header-2", buf, buf_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found header => Test-Header-2: %s", buf);
        }
        free(buf);
    }

    buf_len = httpd_req_get_hdr_value_len(req, "Test-Header-1") + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_hdr_value_str(req, "Test-Header-1", buf, buf_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found header => Test-Header-1: %s", buf);
        }
        free(buf);
    }

    /* Read URL query string length and allocate memory for length + 1,
     * extra byte for null termination */
    buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_url_query_str(req, buf, buf_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found URL query => %s", buf);
            char param[32];
            /* Get value of expected key from query string */
            if (httpd_query_key_value(buf, "query1", param, sizeof(param)) == ESP_OK) {
                ESP_LOGI(TAG, "Found URL query parameter => query1=%s", param);
            }
            if (httpd_query_key_value(buf, "query3", param, sizeof(param)) == ESP_OK) {
                ESP_LOGI(TAG, "Found URL query parameter => query3=%s", param);
            }
            if (httpd_query_key_value(buf, "query2", param, sizeof(param)) == ESP_OK) {
                ESP_LOGI(TAG, "Found URL query parameter => query2=%s", param);
            }
        }
        free(buf);
    }

    /* Set some custom headers */
    httpd_resp_set_hdr(req, "Custom-Header-1", "Custom-Value-1");
    httpd_resp_set_hdr(req, "Custom-Header-2", "Custom-Value-2");

    /* Send response with custom headers and body set as the
     * string passed in user context*/
    const char* resp_str = (const char*) req->user_ctx;
    httpd_resp_send(req, resp_str, HTTPD_RESP_USE_STRLEN);

    /* After sending the HTTP response the old HTTP request
     * headers are lost. Check if HTTP request headers can be read now. */
    if (httpd_req_get_hdr_value_len(req, "Host") == 0) {
        ESP_LOGI(TAG, "Request headers lost");
    }
    return ESP_OK;
}

static const httpd_uri_t hello = {
    .uri       = "/hello",
    .method    = HTTP_GET,
    .handler   = hello_get_handler,
    /* Let's pass response string in user
     * context to demonstrate it's usage */
    .user_ctx  = "Hello World!"
};

/* An HTTP POST handler */
static esp_err_t echo_post_handler(httpd_req_t *req)
{
    char buf[100];
    int ret, remaining = req->content_len;

    while (remaining > 0) {
        /* Read the data for the request */
        if ((ret = httpd_req_recv(req, buf,
                        MIN(remaining, sizeof(buf)))) <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                /* Retry receiving if timeout occurred */
                continue;
            }
            return ESP_FAIL;
        }

        /* Send back the same data */
        httpd_resp_send_chunk(req, buf, ret);
        remaining -= ret;

        /* Log data received */
        ESP_LOGI(TAG, "=========== RECEIVED DATA ==========");
        ESP_LOGI(TAG, "%.*s", ret, buf);
        ESP_LOGI(TAG, "====================================");
    }

    // End response
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static const httpd_uri_t echo = {
    .uri       = "/echo",
    .method    = HTTP_POST,
    .handler   = echo_post_handler,
    .user_ctx  = NULL
};

/* This handler allows the custom error handling functionality to be
 * tested from client side. For that, when a PUT request 0 is sent to
 * URI /ctrl, the /hello and /echo URIs are unregistered and following
 * custom error handler http_404_error_handler() is registered.
 * Afterwards, when /hello or /echo is requested, this custom error
 * handler is invoked which, after sending an error message to client,
 * either closes the underlying socket (when requested URI is /echo)
 * or keeps it open (when requested URI is /hello). This allows the
 * client to infer if the custom error handler is functioning as expected
 * by observing the socket state.
 */
esp_err_t http_404_error_handler(httpd_req_t *req, httpd_err_code_t err)
{
    if (strcmp("/hello", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/hello URI is not available");
        /* Return ESP_OK to keep underlying socket open */
        return ESP_OK;
    } else if (strcmp("/echo", req->uri) == 0) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "/echo URI is not available");
        /* Return ESP_FAIL to close underlying socket */
        return ESP_FAIL;
    }
    /* For any other URI send 404 and close socket */
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Some 404 error message");
    return ESP_FAIL;
}

static esp_err_t play_error_handler(httpd_req_t *req) {
    httpd_resp_sendstr(req, failed_to_play_webpage);
    return ESP_OK;
}

static const httpd_uri_t play_error = {
    .uri       = "/play-error",
    .method    = HTTP_GET,
    .handler   = play_error_handler,
    .user_ctx  = NULL
};

static esp_err_t format_redirect_req(httpd_req_t *req, const char* redirect_uri) {
    esp_err_t err;
    if ((err = httpd_resp_set_status(req, "303")) != ESP_OK) {
        return err;
    }
    if ((err = httpd_resp_set_hdr(req, "Location", redirect_uri)) != ESP_OK) {
        return err;
    }
    if ((err = httpd_resp_set_hdr(req, "Content-Length", "0")) != ESP_OK) {
        return err;
    }
    err = httpd_resp_set_hdr(req, "Connection", "Close");
    return err;
}

static esp_err_t play_post_handler(httpd_req_t *req) {
    uint32_t audio_idx = UINT32_MAX;
    char command[16] = {0};
    bool has_command = false;

    char* buf;
    size_t buf_len;
    buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_url_query_str(req, buf, buf_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found URL query => %s", buf);
            char param[32];
            /* Get value of expected key from query string */
            if (httpd_query_key_value(buf, "fileindex", param, sizeof(param)) == ESP_OK) {
                ESP_LOGI(TAG, "Found URL query parameter => fileindex=%s", param);
                audio_idx = atoi(param);
                ESP_LOGI(TAG, "Audio Index: %d", audio_idx);
            }
            if (httpd_query_key_value(buf, "command", command, sizeof(command)) == ESP_OK) {
                ESP_LOGI(TAG, "Found URL query parameter => command=%s", command);
                has_command = true;
            }
        }
        free(buf);
    }

    if (audio_idx != UINT32_MAX) {
        ESP_LOGI(TAG, "audio len: %d", audio_files->len);
        ESP_LOGI(TAG, "audio idx: %d", audio_idx);
        if (audio_files->len <= audio_idx) {
            ESP_LOGI(TAG, "Audio index is given is larger then number of available files.");
            format_redirect_req(req, "/play-error");
            ESP_ERROR_CHECK(httpd_resp_send(req, "", 0));
            return ESP_OK;
        }
        esp_err_t err = _call_audio_play(audio_idx);
        if (err != ESP_OK) {
            ESP_LOGI(TAG, "Audio command was blocked");
            format_redirect_req(req, "/play-error");
            ESP_ERROR_CHECK(httpd_resp_send(req, "", 0));
            return ESP_OK;
        }
    } else if (has_command) {
        if (strcmp(command, "play") == 0 || strcmp(command, "resume") == 0) {
            aud_resume();
        } else if (strcmp(command, "pause") == 0) {
            aud_pause();
        } else if (strcmp(command, "stop") == 0) {
            aud_stop();
        } else if (strcmp(command, "sine") == 0) {
            aud_play_sine(440);
        } else {
             ESP_LOGW(TAG, "Unknown command received: %s", command);
        }
    }

    httpd_resp_send_err(req, 204, "");

    return ESP_OK;
}

static const httpd_uri_t play = {
    .uri       = "/play",
    .method    = HTTP_POST,
    .handler   = play_post_handler,
    .user_ctx  = NULL
};

static esp_err_t volume_post_handler(httpd_req_t *req) {
    char* buf;
    size_t buf_len;
    char param[32];
    int volume = -1;

    buf_len = req->content_len + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_recv(req, buf, buf_len) <= 0) {
            free(buf);
            return ESP_FAIL;
        }
        buf[buf_len - 1] = '\0'; // Ensure null termination

        if (httpd_query_key_value(buf, "val", param, sizeof(param)) == ESP_OK) {
            volume = atoi(param);
            ESP_LOGI(TAG, "Volume set to: %d", volume);
            aud_set_volume(volume);
        }
        free(buf);
    }
    
    httpd_resp_send_err(req, 204, "");
    return ESP_OK;
}

static const httpd_uri_t volume_uri = {
    .uri       = "/volume",
    .method    = HTTP_POST,
    .handler   = volume_post_handler,
    .user_ctx  = NULL
};

static esp_err_t home_get_handler(httpd_req_t *req) {
    update_home_webpage();
    httpd_resp_sendstr(req, home_webpage);
    return ESP_OK;
}

static const httpd_uri_t home = {
    .uri      = "/home",
    .method   = HTTP_GET,
    .handler  = home_get_handler,
    .user_ctx = NULL
};

static esp_err_t controller_get_handler(httpd_req_t *req) {
    httpd_resp_sendstr(req, audio_controls);
    return ESP_OK;
}

static const httpd_uri_t controller = {
    .uri      = "/controller",
    .method   = HTTP_GET,
    .handler  = controller_get_handler,
    .user_ctx = NULL
};

/* An HTTP GET handler for human detection status */
static esp_err_t human_detection_status_get_handler(httpd_req_t *req)
{
    bool detected = get_human_detection_status();
    char json_response[30];
    snprintf(json_response, sizeof(json_response), "{\"detected\": %s}", detected ? "true" : "false");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_response, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static const httpd_uri_t human_detection_status_uri = {
    .uri       = "/api/human_detection_status",
    .method    = HTTP_GET,
    .handler   = human_detection_status_get_handler,
    .user_ctx  = NULL
};

static httpd_handle_t start_webserver(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;

    // Start the httpd server
    ESP_LOGI(TAG, "Starting server on port: '%d'", config.server_port);
    if (httpd_start(&server, &config) == ESP_OK) {
        // Set URI handlers
        ESP_LOGI(TAG, "Registering URI handlers");
        httpd_register_uri_handler(server, &hello);
        httpd_register_uri_handler(server, &echo);
        httpd_register_uri_handler(server, &play_error);
        httpd_register_uri_handler(server, &play);
        httpd_register_uri_handler(server, &volume_uri);
        httpd_register_uri_handler(server, &home);
        httpd_register_uri_handler(server, &controller);
        httpd_register_uri_handler(server, &human_detection_status_uri); // Register new handler
        return server;
    }

    ESP_LOGI(TAG, "Error starting server!");
    return NULL;
}

static void stop_webserver(httpd_handle_t server)
{
    // Stop the httpd server
    httpd_stop(server);
}

void webserver_handle_disconnect() {
    if (server != NULL) {
        ESP_LOGI(TAG, "Stopping webserver");
        stop_webserver(server);
        server = NULL;
    }
}

void webserver_handle_connect() {
    if (server == NULL) {
        ESP_LOGI(TAG, "Starting webserver");

        if (!is_webserver_initialized) {
            clone_home_webpage_to_ram();
            is_webserver_initialized = true;
        }

        server = start_webserver();
    } 
    else {
        ESP_LOGI(TAG, "Webserver already running.");
    }
}

void init_home_page_lock() {
    uint32_t count = 0;
    while (count < 5 && home_page_lock == NULL) {
        ESP_LOGI(TAG, "Initialising home page lock.");
        vSemaphoreCreateBinary(home_page_lock);
        vTaskDelay(pdMS_TO_TICKS(10));
        count++;
    };
    if (home_page_lock == NULL) {
        ESP_LOGE(TAG, "Failed to initialise home page lock.");
    }
}

uint32_t total_len_filenames(char **files, uint32_t n_files) {
    uint32_t len = 0;
    for (int i = 0; i < n_files; i++) {
        len += strlen(files[i]);
    }

    return len;
}

void construct_audio_controls_webpage() {
    const uint32_t n_files = audio_files->len;
    const uint32_t strlen_fileindexs = n_files < 10 ? n_files : n_files * 2 - 10;
    const uint32_t len_files = total_len_filenames(audio_files->filepaths, audio_files->len);
    
    static const char *button_el = 
        "<form method=\"post\" action=\"/play?fileindex=%d\" target=\"dummyframe\">"
        "<button type=\"submit\" class=\"file-button\" id=\"FILE1\">%s</button>"
        "</form>";
   
    // remove length of formatters
    const uint32_t button_el_len = strlen(button_el) - 4;
    const uint32_t aud_ctrl_fin_len = strlen(audio_controls_final);
    const uint32_t aud_ctr_root_len = strlen(audio_controls);
    const uint32_t total_form_len = aud_ctrl_fin_len + aud_ctr_root_len + len_files + strlen_fileindexs + button_el_len * audio_files->len + 1;

    char *audio_controls_html = (char*) malloc(total_form_len * sizeof(char));
    strcpy(audio_controls_html, audio_controls);

    uint32_t write_idx = strlen(audio_controls);
    for (int i = 0; i < audio_files->len; i++) {
        sprintf(audio_controls_html + write_idx, button_el, i, audio_files->filepaths[i]);
        write_idx += button_el_len + (i < 10 ? 1 : 2) + strlen(audio_files->filepaths[i]);
    }

    strcpy(audio_controls_html + write_idx, audio_controls_final);
    audio_controls = audio_controls_html;
}

void set_audio_filelist(const filelist *aud_files) {
    ESP_LOGI(TAG, "Setting audio file list in webserver.");
    audio_files = copy_filelist(aud_files);
    construct_audio_controls_webpage();
}

void free_audio_filelist() {
    free_filelist(audio_files);
}
