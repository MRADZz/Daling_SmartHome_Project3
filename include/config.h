
#ifndef CONFIG_H
#define CONFIG_H

// "livingroom" | "kitchen" | "bedroom"
#define NODE_ROOM_ID "<livingroom/kitchen/bedroom>"

// Wi-Fi Credentials (Windows 2.4 GHz Mobile Hotspot)
#define WIFI_SSID   "Hotspot/Wifi Name"
#define WIFI_PASS   "Password"

// InfluxDB v2 Configuration
#define INFLUX_URL              "http://192.168.137.1:8086"
#define INFLUX_ORG              "<your organization>"
#define INFLUX_BUCKET           "<your bucket name>"
#define INFLUX_TOKEN            "<your API Token here>"

// MQTT Broker Configuration (Matches MQTT Explorer)
#define MQTT_BROKER_URI         "mqtt://broker.hivemq.com:1883"
#define MQTT_USERNAME           ""
#define MQTT_PASSWORD           ""
#define MQTT_TOPIC_DOOR_CMD     "msuiit/bca152/daling/<room>/door/cmd"
#define MQTT_TOPIC_DOOR_STATUS  "msuiit/bca152/daling/<room>/door/status"

// GPIO Pin Assignments
#define PIN_DHT11               GPIO_NUM_16
#define PIN_PIR                 GPIO_NUM_17
#define PIN_LDR_ADC_CHANNEL     ADC_CHANNEL_4   // GPIO32 (ADC1)
#define PIN_LDR_GPIO            GPIO_NUM_32
#define LDR_USE_INTERNAL_PULLUP 1               // 1 = bare LDR to GND; 0 = external 10k divider
#define PIN_SERVO               GPIO_NUM_13

// Timing & Actuator Parameters
#define SENSOR_INTERVAL_MS      2000
#define UPLOAD_EVERY_N_SAMPLES  1
#define DOOR_AUTO_RELOCK_MS     5000

#endif // CONFIG_H