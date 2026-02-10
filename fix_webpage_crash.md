# Fixing Webpage Crash and Implementing Dynamic Updates

## 1. Problem Description

The application is crashing with a `Guru Meditation Error: Core 0 panic'ed (LoadStoreError)`. The backtrace points to `update_battery_voltage` in `components/wifi_controller/wifi_controller.c`.

This error occurs because the code is attempting to write to read-only memory. The `home_webpage` variable is declared as a `const char*` in `webpages.h`, which places it in read-only flash memory. The `update_battery_voltage` and `update_heap_information` functions try to directly modify this string, leading to a memory access violation.

## 2. High-Level Plan

To fix this, we must stop modifying the `home_webpage` string directly. Instead, for each request to the `/home` endpoint, we will dynamically generate the HTML content by:

1.  Creating a mutable copy of the base `home_webpage` in RAM.
2.  Replacing placeholder values in this copy with up-to-date system information.
3.  Sending the dynamically generated page as the HTTP response.
4.  Freeing the memory used for the copy.

This approach ensures that we do not attempt to write to read-only memory and provides a robust way to display dynamic data.

## 3. Detailed Implementation Steps

The following changes need to be implemented, primarily within `components/wifi_controller/wifi_controller.c`.

### 3.1. Context Files to Read

To understand the full context of these changes, a developer should first read:

*   **`components/wifi_controller/wifi_controller.c`**: This is the main file to be modified. It contains the web server logic.
*   **`components/wifi_controller/webpages.h`**: Contains the base HTML for the webpages, including `home_webpage`.
*   **`main/main.c`**: To understand how the `g_human_detected` status is updated and where the `get_human_detection_status` function is implemented.
*   **`components/wifi_controller/connect.h`**: Shows how `get_human_detection_status` is made available to the `wifi_controller` component.

### 3.2. Refactor `wifi_controller.c`

#### Step 1: Create a Placeholder Replacement Helper

First, create a new helper function to safely replace placeholder content in a dynamically allocated string. This function will be the core of the new approach.

```c
// Add this new helper function
static void replace_html_placeholder(char *html_buffer, const char *id_str, const char *value) {
    char *id_tag_start = strstr(html_buffer, id_str);
    if (!id_tag_start) {
        ESP_LOGE(TAG, "Placeholder %s not found in HTML buffer.", id_str);
        return;
    }

    // Find the start and end of the value to be replaced
    char *value_start = id_tag_start + strlen(id_str);
    char *value_end = strstr(value_start, "<");

    if (!value_end) {
        ESP_LOGE(TAG, "Could not find closing tag for placeholder %s.", id_str);
        return;
    }

    int old_value_len = value_end - value_start;
    int new_value_len = strlen(value);

    // Shift the rest of the content to make space
    memmove(value_start + new_value_len, value_start + old_value_len, strlen(value_end) + 1);

    // Copy the new value into the space
    memcpy(value_start, value, new_value_len);
}
```

#### Step 2: Refactor the Update Functions

Modify the existing `update_...` functions to use the new helper. They will now take the HTML buffer as an argument instead of modifying a global variable.

*   **`update_battery_voltage` -> `update_battery_voltage_html`**:

```c
static void update_battery_voltage_html(char *html_buffer) {
    uint32_t voltage = 0;
    read_voltage(&voltage);
    char val_buffer[14];
    sprintf(val_buffer, "%u V", voltage);
    replace_html_placeholder(html_buffer, "id="BATTERY VOLTAGE">", val_buffer);
}
```

*   **`update_heap_information` -> `update_heap_information_html`**:

```c
static void update_heap_information_html(char *html_buffer) {
    multi_heap_info_t heap_info;
    heap_caps_get_info(&heap_info, MALLOC_CAP_DEFAULT);
    char val_buffer[20];

    sprintf(val_buffer, "%d B", (int)heap_info.total_free_bytes);
    replace_html_placeholder(html_buffer, "id="HEAP MEMORY">", val_buffer);

    sprintf(val_buffer, "%d B", (int)heap_info.largest_free_block);
    replace_html_placeholder(html_buffer, "id="HEAP LARGE BLOCK">", val_buffer);

    if (heap_caps_check_integrity_all(false)) {
        replace_html_placeholder(html_buffer, "id="HEAP CORRUPTION">", "No Corruption");
    } else {
        replace_html_placeholder(html_buffer, "id="HEAP CORRUPTION">", "Corrupted");
    }
}
```

*   **Create `update_human_detection_status_html`**:

```c
static void update_human_detection_status_html(char *html_buffer) {
    bool detected = get_human_detection_status();
    if (detected) {
        replace_html_placeholder(html_buffer, "id="HUMAN_DETECTION">", "DETECTED");
    } else {
        replace_html_placeholder(html_buffer, "id="HUMAN_DETECTION">", "NOT DETECTED");
    }
}
```

#### Step 3: Refactor `home_get_handler`

This is the main entry point for the fix. This handler will now orchestrate the dynamic page generation.

```c
static esp_err_t home_get_handler(httpd_req_t *req) {
    // Allocate a buffer large enough for the page content + dynamic values
    size_t html_buffer_len = strlen(home_webpage) + 200; // Extra 200 bytes for safety
    char *html_buffer = (char *)malloc(html_buffer_len);
    if (!html_buffer) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to allocate memory");
        return ESP_FAIL;
    }
    strcpy(html_buffer, home_webpage); // Copy the base template

    // Call the refactored update functions
    update_battery_voltage_html(html_buffer);
    update_heap_information_html(html_buffer);
    update_human_detection_status_html(html_buffer);

    // Send the dynamically generated content
    httpd_resp_sendstr(req, html_buffer);

    // Free the buffer
    free(html_buffer);
    return ESP_OK;
}
```

#### Step 4: Remove Unused Code

The `update_home_webpage` function and the `home_page_lock` semaphore are now obsolete and should be removed to clean up the code.

1.  Delete the `static SemaphoreHandle_t home_page_lock;` global variable.
2.  Delete the `update_home_webpage()` function.
3.  Delete the `init_home_page_lock()` function and its call in `webserver_handle_connect()`.

## 4. Summary of Changes

The core of the fix is to shift from trying to modify a `const` string in place to dynamically generating the home page on each request. This is achieved by creating a mutable copy of the webpage content in a buffer, using a helper function to safely replace placeholder values, and then sending this buffer as the response. This resolves the memory access crash and provides a more robust and scalable way to handle dynamic data on the webpage.
