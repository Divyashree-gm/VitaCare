// VitaCare health monitor: pins and settings for the ESP8266 NodeMCU
#ifndef CONFIG_H
#define CONFIG_H

// ---------- Patient ----------
// Use a label, never a real patient's name, in a public project.
#define PATIENT_LABEL    "Patient 1"
#define ROOM_LABEL       "Room 1"

// ---------- Pins ----------
#define I2C_SDA_PIN      D2   // MAX30100
#define I2C_SCL_PIN      D1   // MAX30100
#define ECG_PIN          A0   // AD8232 OUTPUT
#define ECG_LO_PLUS_PIN  D5   // AD8232 LO+
#define ECG_LO_MINUS_PIN D6   // AD8232 LO-
#define DHT_PIN          D7   // DHT11 DATA

// ---------- Alert limits ----------
// Demo values only. A clinician must choose limits for a real patient.
#define HEART_RATE_LOW   50
#define HEART_RATE_HIGH  120
#define SPO2_LOW         92
#define ROOM_TEMP_LOW    16
#define ROOM_TEMP_HIGH   35

#define ALERT_HOLD_MS     10000UL    // reading must stay bad this long
#define NO_SIGNAL_HOLD_MS 30000UL    // no pulse reading for this long
#define ALERT_COOLDOWN_MS 120000UL   // gap between repeats of one alert

// ---------- Update rates ----------
#define VITALS_SEND_MS   5000UL
#define ROOM_SEND_MS     30000UL
#define DHT_READ_MS      5000UL
#define ECG_SAMPLE_MS    10          // 100 samples per second

// Set to 1 to draw the ECG in Serial Plotter (115200 baud).
// Other Serial messages are switched off while this is 1.
#define ECG_PLOT         0

// ---------- Blynk virtual pins ----------
#define VP_MONITOR       V0
#define VP_HEART_RATE    V1
#define VP_SPO2          V2
#define VP_ROOM_TEMP     V3
#define VP_HUMIDITY      V4
#define VP_ECG           V5
#define VP_SENSOR_STATUS V6
#define VP_DELIVER_1     V10
#define VP_DELIVER_2     V11
#define VP_ROBOT_STOP    V12
#define VP_ROBOT_RESET   V13
#define VP_ROBOT_STATUS  V14
// V15 (last delivery) is written by robot_wifi

#define HEALTH_EVENT     "health_alert"

// Command values understood by robot_wifi on its V0
#define ROBOT_CMD_STOP   8
#define ROBOT_CMD_RESET  9

#endif
