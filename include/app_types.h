#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"

#define WIFI_CONNECTED_BIT BIT0
#define TIME_SYNCED_BIT    BIT1

typedef struct {
    char room[24];
    float temperature_c;
    float humidity_pct;
    int motion;
    float light_pct;
    int rssi_dbm;
    time_t timestamp;
    bool valid;
} sensor_reading_t;

typedef enum {
    DOOR_CMD_UNLOCK = 1,
    DOOR_CMD_LOCK   = 2
} door_cmd_t;

extern EventGroupHandle_t g_sys_events;
extern QueueHandle_t      g_sensor_queue;
extern QueueHandle_t      g_door_cmd_queue;

#endif // APP_TYPES_H