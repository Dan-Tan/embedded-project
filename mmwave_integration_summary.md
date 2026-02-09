# mmWave Sensor Integration Summary

## Project Goal
Develop an ESP32-based, Wi-Fi-controlled audio alarm system capable of playing MP3 files from an SD card, managing power states, and providing a web interface for control and monitoring.

## mmWave Sensor Integration Status
The system is currently undergoing integration of the **Gravity: mmWave C4001 24GHz Human Presence Detection Sensor (SEN0610)**.

### Communication Method
Initially, a UART interface was attempted. Due to persistent issues and the complex protocol, the communication method was switched to **I2C**.

### I2C Configuration
*   **I2C Slave Address**: `0x2B` (configured via a switch on the sensor module).
*   **ESP32 I2C Peripheral**: `I2C_NUM_0`
*   **ESP32 Pinout for mmWave Sensor**:
    *   **I2C SDA**: ESP32 GPIO 21 (Connects to C4001 `D/T` pin)
    *   **I2C SCL**: ESP32 GPIO 4 (Connects to C4001 `C/R` pin)
    *   **Power**: C4001 `+` pin to ESP32 3.3V or 5V.
    *   **Ground**: C4001 `-` pin to ESP32 GND.

### Component Structure
The mmWave sensor integration is encapsulated within the `components/mmwave_sensor` directory.
*   **`components/mmwave_sensor/CMakeLists.txt`**: Configured for C++ compilation (`.cpp` source files).
*   **`components/mmwave_sensor/mmwave_sensor.h`**: Provides a C-style API for interaction with the mmWave sensor from `main.c`. It defines I2C pins, address, and API functions like `mmwave_init()`, `mmwave_is_presence_detected()`, and `mmwave_set_detection_range()`.
*   **`components/mmwave_sensor/mmwave_sensor.cpp`**: This C++ file implements the core sensor logic. It uses the ESP-IDF I2C driver to communicate following the DFRobot sensor's specific I2C protocol.
    *   Includes `write_reg()` and `read_reg()` helper functions that handle I2C transactions including **repeated start** conditions for read operations.
    *   Includes `analysis_response()` function to validate the 8-byte response frame from the sensor (checking start/end bytes, command type, and checksum).
    *   `mmwave_init()`: Initializes the ESP32's I2C peripheral, performs initial sensor status checks, and sets the functional mode (e.g., Exit Mode).
    *   `mmwave_is_presence_detected()`: Queries the sensor for presence status and analyzes the response.
    *   `mmwave_set_detection_range()`: Sets the detection range parameters.
*   **`main/main.c`**: Initializes the `mmwave_sensor` component and continuously logs the presence detection status in its main loop.

## Key Challenges Addressed
1.  **Communication Protocol Choice**: Switched from UART (which proved difficult to debug) to I2C, as the sensor supports both.
2.  **Pin Selection**: Carefully selected non-conflicting GPIOs for I2C (GPIO 21 SDA, GPIO 4 SCL).
3.  **I2C Address Mismatch**: Corrected the `MMWAVE_I2C_ADDR` from `0x2A` to `0x2B` to match the physical switch setting on the sensor.
4.  **DFRobot I2C Protocol Implementation**: The DFRobot sensor uses a specific I2C protocol involving an 8-byte response frame with start/end bytes, command type, value, and checksum. This required careful porting of the DFRobot Arduino library's I2C logic into ESP-IDF C++, including:
    *   Implementing a proper **repeated start** I2C read transaction.
    *   Implementing an `analysis_response` function for robust validation of sensor responses.

## Remaining Debugging/Next Steps
The last modification aimed to fix the "I2C write to reg 0x01 failed" issue (which appeared when no presence was detected) by implementing a true repeated start I2C read in `mmwave_sensor.cpp`.

**User needs to:**
1.  **Recompile and flash the ESP32 firmware** with the latest changes.
2.  **Monitor the serial output**. Pay close attention to logs from the `MMWAVE_SENSOR` tag.
3.  **Provide logs**: The `ESP_LOG_BUFFER_HEXDUMP` outputs for I2C responses and any `I2C write/read failed` messages will be critical for further debugging. We need to confirm if the `read_reg` calls are now succeeding consistently and if `analysis_response` is validating the data correctly.

## Resources
*   **DFRobot SEN0610 Product Page/Wiki**: [https://www.dfrobot.com/product-1981.html](https://www.dfrobot.com/product-1981.html) (or search for "SEN0610 DFRobot WIKI")
*   **DFRobot_C4001 GitHub Repository (Source Code)**: [https://github.com/DFRobot/DFRobot_C4001/tree/master/src](https://github.com/DFRobot/DFRobot_C4001/tree/master/src) (Contains `DFRobot_C4001.h` and `DFRobot_C4001.cpp` which were used for protocol analysis).
