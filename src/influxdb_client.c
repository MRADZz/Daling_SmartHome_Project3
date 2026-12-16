#include "influxdb_client.h"
#include "config.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "INFLUXDB";

esp_err_t influxdb_write_reading(const sensor_reading_t *r) {
    if (!r || !r->valid) return ESP_ERR_INVALID_ARG;

    char url[256];
    snprintf(url, sizeof(url), "%s/api/v2/write?org=%s&bucket=%s&precision=s",
             INFLUX_URL, INFLUX_ORG, INFLUX_BUCKET);

    char auth_header[192];
    snprintf(auth_header, sizeof(auth_header), "Token %s", INFLUX_TOKEN);

    char line[256];
    if (r->timestamp > 1700000000) {
        snprintf(line, sizeof(line),
                 "environment,room=%s temperature=%.1f,humidity=%.1f,motion=%di,light=%.1f,rssi=%di %lld",
                 r->room, r->temperature_c, r->humidity_pct,
                 r->motion, r->light_pct, r->rssi_dbm, (long long)r->timestamp);
    } else {
        snprintf(line, sizeof(line),
                 "environment,room=%s temperature=%.1f,humidity=%.1f,motion=%di,light=%.1f,rssi=%di",
                 r->room, r->temperature_c, r->humidity_pct,
                 r->motion, r->light_pct, r->rssi_dbm);
    }

    esp_http_client_config_t http_cfg = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000
    };

    esp_http_client_handle_t client = esp_http_client_init(&http_cfg);
    if (!client) return ESP_FAIL;

    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "text/plain; charset=utf-8");
    esp_http_client_set_post_field(client, line, strlen(line));

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        if (status == 204) {
            ESP_LOGI(TAG, "Logged -> %s", line);
        } else {
            ESP_LOGW(TAG, "InfluxDB HTTP status %d for: %s", status, line);
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGE(TAG, "InfluxDB write failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return err;
}