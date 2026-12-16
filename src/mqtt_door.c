#include "mqtt_door.h"
#include "app_types.h"
#include "config.h"
#include "mqtt_client.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "MQTT_DOOR";
static esp_mqtt_client_handle_t s_mqtt_client = NULL;

#define SERVO_DUTY_UNLOCKED 410
#define SERVO_DUTY_LOCKED   1229

static void servo_set_locked(bool locked) {
    uint32_t duty = locked ? SERVO_DUTY_LOCKED : SERVO_DUTY_UNLOCKED;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);

    const char *state_str = locked ? "LOCKED" : "UNLOCKED";
    ESP_LOGI(TAG, "Main door servo -> %s", state_str);
    if (s_mqtt_client) {
        esp_mqtt_client_publish(s_mqtt_client, MQTT_TOPIC_DOOR_STATUS, state_str, 0, 1, 1);
    }
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Connected to MQTT broker; subscribing to %s", MQTT_TOPIC_DOOR_CMD);
            esp_mqtt_client_subscribe(event->client, MQTT_TOPIC_DOOR_CMD, 1);
            esp_mqtt_client_publish(event->client, MQTT_TOPIC_DOOR_STATUS, "LOCKED", 0, 1, 1);
            break;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT broker disconnected! Auto-reconnect active...");
            break;

        case MQTT_EVENT_DATA: {
            char topic[128] = {0};
            char payload[64] = {0};
            int t_len = (event->topic_len < (int)sizeof(topic) - 1) ? event->topic_len : (int)sizeof(topic) - 1;
            int d_len = (event->data_len < (int)sizeof(payload) - 1) ? event->data_len : (int)sizeof(payload) - 1;
            memcpy(topic, event->topic, t_len);
            memcpy(payload, event->data, d_len);

            if (strcmp(topic, MQTT_TOPIC_DOOR_CMD) != 0) {
                ESP_LOGW(TAG, "Ignored unexpected topic: '%s'", topic);
                break;
            }

            door_cmd_t cmd;
            if (strcmp(payload, "UNLOCK") == 0) {
                cmd = DOOR_CMD_UNLOCK;
                xQueueSend(g_door_cmd_queue, &cmd, 0);
            } else if (strcmp(payload, "LOCK") == 0) {
                cmd = DOOR_CMD_LOCK;
                xQueueSend(g_door_cmd_queue, &cmd, 0);
            } else {
                ESP_LOGW(TAG, "Ignored malformed/unsupported payload: '%s' (expected UNLOCK or LOCK)", payload);
            }
            break;
        }

        default:
            break;
    }
}

void mqtt_door_init(void) {
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_TIMER_14_BIT,
        .timer_num        = LEDC_TIMER_0,
        .freq_hz          = 50,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    ledc_channel_config_t ledc_channel = {
        .speed_mode     = LEDC_LOW_SPEED_MODE,
        .channel        = LEDC_CHANNEL_0,
        .timer_sel      = LEDC_TIMER_0,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = PIN_SERVO,
        .duty           = SERVO_DUTY_LOCKED,
        .hpoint         = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .credentials.client_id = "esp32-livingroom-door-daling",
        .credentials.username = (strlen(MQTT_USERNAME) > 0) ? MQTT_USERNAME : NULL,
        .credentials.authentication.password = (strlen(MQTT_PASSWORD) > 0) ? MQTT_PASSWORD : NULL,
    };

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_mqtt_client);
}

void servo_control_task(void *pvParameters) {
    door_cmd_t cmd;
    servo_set_locked(true);

    while (1) {
        if (xQueueReceive(g_door_cmd_queue, &cmd, portMAX_DELAY) == pdTRUE) {
            if (cmd == DOOR_CMD_UNLOCK) {
                servo_set_locked(false);
                ESP_LOGI(TAG, "Auto-relocking door in %d ms...", DOOR_AUTO_RELOCK_MS);
                vTaskDelay(pdMS_TO_TICKS(DOOR_AUTO_RELOCK_MS));
                servo_set_locked(true);
            } else if (cmd == DOOR_CMD_LOCK) {
                servo_set_locked(true);
            }
        }
    }
}