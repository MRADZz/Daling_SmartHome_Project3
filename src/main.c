#include <string.h>
#include "nvs_flash.h"
#include "esp_log.h"
#include "app_types.h"
#include "config.h"
#include "wifi_sntp.h"
#include "sensors.h"
#include "influxdb_client.h"
#include "mqtt_door.h"

static const char *TAG = "MAIN";

EventGroupHandle_t g_sys_events     = NULL;
QueueHandle_t      g_sensor_queue   = NULL;
QueueHandle_t      g_door_cmd_queue = NULL;

static void sensor_acquisition_task(void *pvParameters) {
    TickType_t last_wake = xTaskGetTickCount();
    sensor_reading_t reading;

    while (1) {
        if (sensors_read_all(&reading) == ESP_OK && reading.valid) {
            ESP_LOGI(TAG, "[%s] T=%.1fC H=%.1f%% Motion=%d Light=%.1f%% RSSI=%ddBm",
                     reading.room, reading.temperature_c, reading.humidity_pct,
                     reading.motion, reading.light_pct, reading.rssi_dbm);
            xQueueSend(g_sensor_queue, &reading, 0);
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_INTERVAL_MS));
    }
}

static void influx_upload_task(void *pvParameters) {
    sensor_reading_t reading;
    int sample_counter = 0;

    while (1) {
        if (xQueueReceive(g_sensor_queue, &reading, portMAX_DELAY) == pdTRUE) {
            sample_counter++;
            if (sample_counter >= UPLOAD_EVERY_N_SAMPLES || reading.motion == 1) {
                sample_counter = 0;
                EventBits_t bits = xEventGroupGetBits(g_sys_events);
                if (bits & WIFI_CONNECTED_BIT) {
                    influxdb_write_reading(&reading);
                } else {
                    ESP_LOGW(TAG, "Skipping InfluxDB upload: Wi-Fi offline");
                }
            }
        }
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Booting Smart Home Node: %s", NODE_ROOM_ID);

    g_sys_events     = xEventGroupCreate();
    g_sensor_queue   = xQueueCreate(10, sizeof(sensor_reading_t));
    g_door_cmd_queue = xQueueCreate(4, sizeof(door_cmd_t));

    sensors_init();
    wifi_sntp_init();

    xEventGroupWaitBits(g_sys_events, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(10000));

    xTaskCreate(sensor_acquisition_task, "sensor_task", 4096, NULL, 5, NULL);
    xTaskCreate(influx_upload_task,      "influx_task", 6144, NULL, 4, NULL);

    if (strcmp(NODE_ROOM_ID, "livingroom") == 0) {
        mqtt_door_init();
        xTaskCreate(servo_control_task, "servo_task", 3072, NULL, 6, NULL);
    }
}