#include "sensors.h"
#include "config.h"
#include "wifi_sntp.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "esp_log.h"
#include <string.h>

#ifndef ADC_ATTEN_DB_12
#define ADC_ATTEN_DB_12 ADC_ATTEN_DB_11
#endif

static const char *TAG = "SENSORS";
static adc_oneshot_unit_handle_t s_adc1_handle;
static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static int wait_pin_level(gpio_num_t pin, int level, int timeout_us) {
    int elapsed = 0;
    while (gpio_get_level(pin) != level) {
        if (elapsed++ >= timeout_us) return -1;
        esp_rom_delay_us(1);
    }
    return elapsed;
}

static esp_err_t dht11_read(float *temp_c, float *hum_pct) {
    uint8_t bytes[5] = {0};

    gpio_set_direction(PIN_DHT11, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_DHT11, GPIO_PULLUP_ONLY);
    esp_rom_delay_us(5);
    int idle_level = gpio_get_level(PIN_DHT11);

    gpio_set_direction(PIN_DHT11, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_DHT11, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    portENTER_CRITICAL(&s_dht_mux);
    gpio_set_direction(PIN_DHT11, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_DHT11, GPIO_PULLUP_ONLY);
    esp_rom_delay_us(15);

    if (wait_pin_level(PIN_DHT11, 0, 120) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "DHT11 stage 1 timeout (idle=%d, line stayed HIGH)", idle_level);
        return ESP_ERR_TIMEOUT;
    }
    if (wait_pin_level(PIN_DHT11, 1, 120) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "DHT11 stage 2 timeout (stuck LOW)");
        return ESP_ERR_TIMEOUT;
    }
    if (wait_pin_level(PIN_DHT11, 0, 120) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "DHT11 stage 3 timeout (stuck HIGH)");
        return ESP_ERR_TIMEOUT;
    }

    for (int i = 0; i < 40; i++) {
        if (wait_pin_level(PIN_DHT11, 1, 100) < 0) {
            portEXIT_CRITICAL(&s_dht_mux);
            ESP_LOGW(TAG, "DHT11 bit %d low-phase timeout", i);
            return ESP_ERR_TIMEOUT;
        }
        int high_us = wait_pin_level(PIN_DHT11, 0, 120);
        if (high_us < 0) {
            portEXIT_CRITICAL(&s_dht_mux);
            ESP_LOGW(TAG, "DHT11 bit %d high-phase timeout", i);
            return ESP_ERR_TIMEOUT;
        }
        bytes[i / 8] <<= 1;
        if (high_us > 40) {
            bytes[i / 8] |= 1;
        }
    }
    portEXIT_CRITICAL(&s_dht_mux);

    uint8_t checksum = (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]);
    if (checksum != bytes[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    float h = bytes[0] + (bytes[1] * 0.1f);
    float t = bytes[2] + (bytes[3] * 0.1f);
    if (h < 5.0f || h > 100.0f || t < -10.0f || t > 60.0f) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    *hum_pct = h;
    *temp_c  = t;
    return ESP_OK;
}

void sensors_init(void) {
    gpio_config_t pir_cfg = {
        .pin_bit_mask = (1ULL << PIN_PIR),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&pir_cfg));

    gpio_reset_pin(PIN_DHT11);
    gpio_set_direction(PIN_DHT11, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_DHT11, GPIO_PULLUP_ONLY);

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_cfg, &s_adc1_handle));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc1_handle, PIN_LDR_ADC_CHANNEL, &chan_cfg));

    if (LDR_USE_INTERNAL_PULLUP) {
        rtc_gpio_pullup_en(PIN_LDR_GPIO);
        gpio_set_pull_mode(PIN_LDR_GPIO, GPIO_PULLUP_ONLY);
    }
}

esp_err_t sensors_read_all(sensor_reading_t *out) {
    memset(out, 0, sizeof(sensor_reading_t));
    strncpy(out->room, NODE_ROOM_ID, sizeof(out->room) - 1);

    esp_err_t dht_err = dht11_read(&out->temperature_c, &out->humidity_pct);
    if (dht_err != ESP_OK) {
        ESP_LOGW(TAG, "[%s] Rejected invalid DHT11 read (%s)",
                 NODE_ROOM_ID, esp_err_to_name(dht_err));
        out->valid = false;
        return dht_err;
    }

    out->motion = gpio_get_level(PIN_PIR) ? 1 : 0;

    int raw_sum = 0;
    for (int i = 0; i < 8; i++) {
        int val = 0;
        adc_oneshot_read(s_adc1_handle, PIN_LDR_ADC_CHANNEL, &val);
        raw_sum += val;
    }
    int avg_raw = raw_sum / 8;
    int adjusted = LDR_USE_INTERNAL_PULLUP ? (4095 - avg_raw) : avg_raw;
    if (adjusted < 0) adjusted = 0;
    if (adjusted > 4095) adjusted = 4095;
    out->light_pct = (adjusted / 4095.0f) * 100.0f;

    out->rssi_dbm  = wifi_get_rssi();
    out->timestamp = time(NULL);
    out->valid     = true;
    return ESP_OK;
}