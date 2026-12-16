#ifndef INFLUXDB_CLIENT_H
#define INFLUXDB_CLIENT_H

#include "app_types.h"
#include "esp_err.h"

esp_err_t influxdb_write_reading(const sensor_reading_t *r);

#endif // INFLUXDB_CLIENT_H