#ifndef MQTT_DOOR_H
#define MQTT_DOOR_H

void mqtt_door_init(void);
void servo_control_task(void *pvParameters);

#endif // MQTT_DOOR_H