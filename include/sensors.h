#ifndef SENSORS_H
#define SENSORS_H

#include "app_types.h"
#include "esp_err.h"

void      sensors_init(void);
esp_err_t sensors_read_all(sensor_reading_t *out);

#endif // SENSORS_H