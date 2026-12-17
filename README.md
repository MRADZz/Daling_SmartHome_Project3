# Daling_SmartHome_Project3

3-room ESP32 smart home monitor (Living Room, Bedroom, Kitchen) built for BCA152. Each ESP32 reads temperature, humidity, motion, light, and Wi-Fi RSSI, sends it to InfluxDB v2, and plots it in Grafana. The Living Room board also drives an SG90 servo door lock over MQTT.

If you want the full step-by-step walkthrough with screenshots, see `Project 3 Documentary.pdf` in this repo.

## Parts

- 3x ESP32 Dev Module
- 3x DHT11 temperature/humidity sensor (3-pin) — see notes below about the dead ones
- 3x PIR motion sensor
- 3x LDR (photoresistor)
- 1x SG90 micro servo (Living Room only)
- 1x 5 kΩ resistor (only used while testing the 9 kΩ DHT11)
- Breadboards, jumper wires, USB cables / 5 V adapters

## Software

- VS Code + PlatformIO (`espressif32 @ 6.13.0`, ESP-IDF 5.5.3, monitor at `115200`)
- InfluxDB v2 OSS (`v2.10.3`)
- Grafana OSS (`v13.4.0`)
- MQTT Explorer (connecting to `broker.hivemq.com:1883`)

## Wiring

Unplug USB before moving any wires around. Reversing `VIN` and `GND` will fry the DHT11 or PIR.

| Part | Pin / Wire | ESP32 Pin | Where |
| --- | --- | --- | --- |
| DHT11 | VCC / OUT / GND | VIN / D16 / GND | All nodes |
| PIR | VCC / OUT / GND (pull off the white dome to read labels) | VIN / D17 / GND | All nodes |
| LDR | Either leg | D32 / GND | All nodes |
| SG90 Servo | Brown / Red-Orange / Yellow | GND / VIN / D13 | Living Room only |

The LDR doesn't need an external voltage divider because `LDR_USE_INTERNAL_PULLUP` is set to `1` in `config.h`, which turns on the ESP32's internal pull-up on GPIO32.

## How to run it

1. Start InfluxDB (`influxd`), open `http://localhost:8086`, and set up org `msuiit_bca152` and bucket `smarthome`. Generate a custom read/write API token for `smarthome` and keep it somewhere safe.
2. Turn on a 2.4 GHz mobile hotspot on your PC/phone (ESP32 doesn't support 5 GHz). Run `ipconfig` and grab the IPv4 address under the hotspot adapter (`Local Area Connection* 2`, usually `192.168.137.1`).
3. Copy `include/config.h.example` to `include/config.h` and fill in your hotspot SSID/password, InfluxDB URL (`http://<hotspot-ip>:8086`), and API token. Keep `config.h` out of Git.
4. Change `#define NODE_ROOM_ID` in `include/config.h` to `"livingroom"`, `"bedroom"`, or `"kitchen"` depending on which board you're flashing, then upload via PlatformIO. (The first ESP-IDF build takes ~5–15 minutes.)
5. In Grafana (`http://localhost:3000`), add InfluxDB as a data source using Flux, pointing to `http://localhost:8086/` with your org, bucket, and token.
6. Create the dashboard (`Smart Home (3 Rooms)`) with 3 time-series panels (`Living Room`, `Bedroom`, `Kitchen`). Each panel runs 5 Flux queries for `temperature`, `humidity`, `light`, `rssi` (`fn: mean`), and `motion` (`fn: max`), locked to `r["room"] == "<room>"`. Add a field override on `motion` to put it on the right Y-axis with soft max `1` so 0/1 spikes don't get buried under the humidity and RSSI lines.
7. To test the door servo, connect MQTT Explorer to `broker.hivemq.com:1883` and publish `UNLOCK` (raw, QoS 1) to `msuiit/bca152/daling/livingroom/door/cmd`. It unlocks and re-locks on its own after 5 seconds. Status is published to `msuiit/bca152/daling/livingroom/door/status`.

## Notes and workarounds

- **Bad DHT11 sensors:** The short unlabeled DHT11 module (9 kΩ pull-up) kept throwing `ESP_ERR_TIMEOUT` while the longer labeled ones (~3.3 kΩ) worked. Putting a 5 kΩ resistor in parallel across `VIN` and `D16` (drops it to ~3.2 kΩ) didn't fix it. Patching `src/sensors.c` (`pdMS_TO_TICKS(25)` start delay so FreeRTOS ticks don't clip the pulse short, brief active-high release, and wider timeouts) showed `D16` staying stuck high on handshake stage 1, so that module just never replied.
- **Switching sensors between boards:** Because of dead DHT11s, the screenshots in the PDF were taken with 2 working sensors (power moved from Living Room to Kitchen), and by the final demo recording only 1 DHT11 still worked. All 3 ESP32s are flashed with their own room IDs and the working DHT11 gets moved between them one at a time (unplugging USB before each swap). That's why timestamps are staggered in Grafana. Since `sensors_read_all()` returns early on a failed DHT11 read, idle boards don't overwrite earlier data with zeros.
- **Separate room panels in Grafana:** I started with 5 shared metric graphs using `\${Room:regex}`, which got messy fast and pulled all 15 lines into one panel once everything ran together. Switching to 3 room panels filtered directly by `r["room"] == "<room>"` was way easier to read.
- **Mobile hotspot:** Used a Windows 2.4 GHz hotspot instead of router Wi-Fi since ESP32 only connects on 2.4 GHz.

## AI use

Used Gemini along the way to help debug the DHT11 timing in `src/sensors.c`, write the Grafana Flux queries, troubleshoot the 9 kΩ pull-up issue, and clean up this README. All wiring, flashing, testing, and documentation screenshots were done manually.
