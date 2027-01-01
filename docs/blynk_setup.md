# Blynk setup

You need two devices, because each ESP8266 must have its own token. The **Monitor** device holds the dashboard. The **Robot** device only receives commands.

## 1. Template: VitaCare Monitor

Create a template with hardware *ESP8266* and connection *WiFi*, then add these datastreams (type: Virtual Pin).

| Pin | Name | Data type | Range | Widget |
|---|---|---|---|---|
| V0 | Monitor | Integer | 0 to 1 | Switch |
| V1 | Heart rate | Integer | 0 to 250 | Gauge |
| V2 | SpO2 | Integer | 0 to 100 | Gauge |
| V3 | Room temperature | Double | 0 to 60 | Label |
| V4 | Humidity | Double | 0 to 100 | Label |
| V5 | ECG value | Integer | 0 to 1023 | Label |
| V6 | Sensor status | String | | Label |
| V10 | Deliver room 1 | Integer | 0 to 1 | Push button |
| V11 | Deliver room 2 | Integer | 0 to 1 | Push button |
| V12 | Stop robot | Integer | 0 to 1 | Push button |
| V13 | Reset robot | Integer | 0 to 1 | Push button |
| V14 | Robot status | String | | Label |
| V15 | Last delivery | String | | Label |

If your plan limits the number of widgets, leave out V3, V4 and V5 first.

## 2. Events

In the same template, open **Events & Notifications** and create two events. Turn on push notifications for both.

| Event name | Event code | Type |
|---|---|---|
| Health alert | `health_alert` | Critical |
| Robot alert | `robot_alert` | Warning |

The codes must match exactly.

## 3. Template: VitaCare Robot

Create a second template with one datastream:

| Pin | Name | Data type | Range |
|---|---|---|---|
| V0 | Command | Integer | 0 to 9 |

It needs no widgets.

## 4. Devices and tokens

Create one device from each template. Copy the values from *Device Info* into the `secrets.h` files:

| Value | `health_monitor/secrets.h` | `robot_wifi/secrets.h` |
|---|---|---|
| Template ID and name | Monitor | Robot |
| `BLYNK_AUTH_TOKEN` | Monitor token | Robot token |
| Other device's token | `ROBOT_AUTH_TOKEN` | `MONITOR_AUTH_TOKEN` |

If Serial Monitor shows a Blynk API error, set `BLYNK_API_HOST` to your region's server address.

## Message limit

Blynk's free plan limits messages per month. With the Monitor switch on, the health board sends at most about 2,400 messages an hour. Turn the switch off when you are not using it. Heart rate, SpO2 and room temperature alerts keep working with the switch off. The "no pulse reading" alert works only while it is on.

## ECG waveform

Streaming a full ECG would use too many messages, so Blynk shows only an occasional value. To see the waveform, set `ECG_PLOT` to `1` in `health_monitor/config.h`, upload, and open Serial Plotter at 115200 baud. Use a laptop running on its battery.
