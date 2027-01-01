/*
  VitaCare health monitor: ESP8266 NodeMCU

  Reads heart rate and SpO2 (MAX30100), ECG (AD8232) and room temperature
  and humidity (DHT11). Sends them to Blynk, raises alerts, and forwards
  the dashboard's delivery buttons to the robot.

  Student prototype. Not a medical device.
*/
#include "secrets.h"
#include "config.h"

#if !ECG_PLOT
#define BLYNK_PRINT Serial
#endif

#include <Wire.h>
#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <MAX30100_PulseOximeter.h>
#include <DHT.h>
#include "blynk_api.h"
#include "alarm.h"

PulseOximeter pox;
DHT dht(DHT_PIN, DHT11);

bool poxReady = false;
bool monitorOn = false;

int heartRate = 0;            // 0 = no valid reading
int spo2 = 0;                 // 0 = no valid reading
float roomTemp = NAN;
float humidity = NAN;
int ecgValue = 0;
bool leadsOff = true;
String lastSensorStatus;

// Button presses waiting to be forwarded to the robot
int pendingRooms = 0;
bool pendingStop = false;
bool pendingReset = false;

unsigned long lastVitalsSend = 0;
unsigned long lastRoomSend = 0;
unsigned long lastDhtRead = 0;
unsigned long lastEcgSample = 0;
unsigned long lastPoxRetry = 0;
unsigned long lastBlynkTry = 0;
unsigned long lastAlertCheck = 0;

Alarm heartRateAlarm(ALERT_HOLD_MS, ALERT_COOLDOWN_MS);
Alarm spo2Alarm(ALERT_HOLD_MS, ALERT_COOLDOWN_MS);
Alarm roomTempAlarm(ALERT_HOLD_MS, ALERT_COOLDOWN_MS);
Alarm noSignalAlarm(NO_SIGNAL_HOLD_MS, ALERT_COOLDOWN_MS);

// ---------- Function list ----------
void startPulseSensor();
void readPulse();
void readEcg();
void readRoom();
void sendReadings();
void checkAlerts();
void raiseAlert(Alarm &alarm, bool bad, const String &message);
String sensorStatus();
void keepBlynkConnected();
void forwardRobotCommands();
bool sendRobotCommand(int command);

// ---------- Blynk ----------
BLYNK_CONNECTED() {
  Blynk.syncVirtual(VP_MONITOR);     // restore the switch after a restart
  lastSensorStatus = "";             // send the status again
}

BLYNK_WRITE(VP_MONITOR) {
  monitorOn = param.asInt() == 1;
  lastSensorStatus = "";
}

BLYNK_WRITE(VP_DELIVER_1)   { if (param.asInt() == 1) pendingRooms |= 1; }
BLYNK_WRITE(VP_DELIVER_2)   { if (param.asInt() == 1) pendingRooms |= 2; }
BLYNK_WRITE(VP_ROBOT_RESET) { if (param.asInt() == 1) pendingReset = true; }
BLYNK_WRITE(VP_ROBOT_STOP) {
  if (param.asInt() == 1) {
    pendingStop = true;
    pendingRooms = 0;                // STOP cancels waiting deliveries
    pendingReset = false;
  }
}

// ---------- Setup and loop ----------
void setup() {
  Serial.begin(115200);

  pinMode(ECG_LO_PLUS_PIN, INPUT);
  pinMode(ECG_LO_MINUS_PIN, INPUT);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  dht.begin();
  startPulseSensor();

  // Connects in the background, so sensors run even without Wi-Fi.
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Blynk.config(BLYNK_AUTH_TOKEN);
}

void loop() {
  readPulse();                       // must run as often as possible
  readEcg();
  readRoom();
  keepBlynkConnected();
  sendReadings();
  checkAlerts();
  forwardRobotCommands();
}

// ---------- Sensors ----------
void startPulseSensor() {
  poxReady = pox.begin();
  if (poxReady) pox.setIRLedCurrent(MAX30100_LED_CURR_7_6MA);
#if !ECG_PLOT
  Serial.println(poxReady ? F("MAX30100 ready")
                          : F("MAX30100 not found, check wiring"));
#endif
}

void readPulse() {
  if (!poxReady) {
    heartRate = 0;
    spo2 = 0;
    if (millis() - lastPoxRetry >= 10000) {
      lastPoxRetry = millis();
      startPulseSensor();
    }
    return;
  }

  pox.update();
  const float rate = pox.getHeartRate();
  const int oxygen = pox.getSpO2();
  heartRate = (rate >= 20 && rate <= 250) ? (int)(rate + 0.5f) : 0;
  spo2 = (heartRate > 0 && oxygen > 0 && oxygen <= 100) ? oxygen : 0;
}

void readEcg() {
  if (millis() - lastEcgSample < ECG_SAMPLE_MS) return;
  lastEcgSample = millis();

  leadsOff = digitalRead(ECG_LO_PLUS_PIN) == HIGH ||
             digitalRead(ECG_LO_MINUS_PIN) == HIGH;
  ecgValue = leadsOff ? 0 : analogRead(ECG_PIN);
#if ECG_PLOT
  Serial.println(ecgValue);
#endif
}

void readRoom() {
  if (millis() - lastDhtRead < DHT_READ_MS) return;
  lastDhtRead = millis();
  roomTemp = dht.readTemperature();
  humidity = dht.readHumidity();
}

String sensorStatus() {
  String text;
  if (!poxReady) text = "Pulse sensor not found";
  else if (heartRate == 0) text = "No pulse reading";
  else text = "Pulse OK";
  text += leadsOff ? ", ECG leads off" : ", ECG OK";
  if (isnan(roomTemp)) text += ", DHT11 error";
  return text;
}

// ---------- Sending to Blynk ----------
void sendReadings() {
  // Nothing is streamed while the Monitor switch is off. This saves the
  // monthly message limit on the free plan. Alerts still work.
  if (!monitorOn || !Blynk.connected()) return;
  const unsigned long now = millis();

  if (now - lastVitalsSend >= VITALS_SEND_MS) {
    lastVitalsSend = now;
    Blynk.virtualWrite(VP_HEART_RATE, heartRate);
    Blynk.virtualWrite(VP_SPO2, spo2);
    if (!leadsOff) Blynk.virtualWrite(VP_ECG, ecgValue);

    const String status = sensorStatus();
    if (status != lastSensorStatus) {
      lastSensorStatus = status;
      Blynk.virtualWrite(VP_SENSOR_STATUS, status);
    }
  }

  if (now - lastRoomSend >= ROOM_SEND_MS) {
    lastRoomSend = now;
    if (!isnan(roomTemp)) Blynk.virtualWrite(VP_ROOM_TEMP, roomTemp);
    if (!isnan(humidity)) Blynk.virtualWrite(VP_HUMIDITY, humidity);
  }
}

// ---------- Alerts ----------
void raiseAlert(Alarm &alarm, bool bad, const String &message) {
  if (!alarm.due(bad, millis()) || !Blynk.connected()) return;

  const String text =
      String(PATIENT_LABEL) + ", " + ROOM_LABEL + ": " + message;
  Blynk.logEvent(HEALTH_EVENT, text);
  alarm.markSent(millis());
#if !ECG_PLOT
  Serial.println("ALERT " + text);
#endif
}

void checkAlerts() {
  if (millis() - lastAlertCheck < 500) return;
  lastAlertCheck = millis();

  raiseAlert(heartRateAlarm,
             heartRate > 0 && (heartRate < HEART_RATE_LOW ||
                               heartRate > HEART_RATE_HIGH),
             "Heart rate " + String(heartRate) + " bpm");

  raiseAlert(spo2Alarm, spo2 > 0 && spo2 < SPO2_LOW,
             "SpO2 " + String(spo2) + "%");

  raiseAlert(roomTempAlarm,
             !isnan(roomTemp) && (roomTemp < ROOM_TEMP_LOW ||
                                  roomTemp > ROOM_TEMP_HIGH),
             "Room temperature " + String(roomTemp, 1) + " C");

  // The sensor cannot tell a loose finger from a missing pulse, so staff
  // are asked to check both.
  raiseAlert(noSignalAlarm, monitorOn && heartRate == 0,
             "No pulse reading. Check the sensor and the patient");
}

// ---------- Connection ----------
void keepBlynkConnected() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (Blynk.connected()) {
    Blynk.run();
  } else if (lastBlynkTry == 0 || millis() - lastBlynkTry >= 15000) {
    Blynk.connect(3000);
    lastBlynkTry = millis();
  }
}

// ---------- Robot buttons ----------
bool sendRobotCommand(int command) {
  return blynkApiGet(String("update?token=") + ROBOT_AUTH_TOKEN +
                     "&v0=" + String(command));
}

void forwardRobotCommands() {
  if (!pendingStop && !pendingReset && pendingRooms == 0) return;
  if (!Blynk.connected()) return;

  int command;
  if (pendingStop) {
    command = ROBOT_CMD_STOP;
    pendingStop = false;
  } else if (pendingReset) {
    command = ROBOT_CMD_RESET;
    pendingReset = false;
  } else {
    command = pendingRooms;          // 1, 2 or 3 (both rooms)
    pendingRooms = 0;
  }

  // Written first, so the robot's own reply always comes after it.
  Blynk.virtualWrite(VP_ROBOT_STATUS, "Sending command to robot");
  if (!sendRobotCommand(command)) {
    Blynk.virtualWrite(VP_ROBOT_STATUS, "Command failed, press again");
  }
}
