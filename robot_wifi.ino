/*
  VitaCare robot Wi-Fi link: ESP8266 NodeMCU mounted on the robot

  Receives delivery commands from Blynk, starts scheduled deliveries, passes
  both to the Uno over serial, and sends the robot's status to the main
  VitaCare dashboard.
*/
#include "secrets.h"
#include "config.h"

#define BLYNK_PRINT Serial

#include <time.h>
#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <SoftwareSerial.h>
#include "blynk_api.h"

SoftwareSerial robotLink;

// Updates waiting to go to the dashboard
struct DashboardUpdate {
  String status;      // V14
  String delivery;    // V15, empty = leave unchanged
  String alert;       // phone notification, empty = none
};
const int QUEUE_SIZE = 8;
DashboardUpdate updates[QUEUE_SIZE];
int queueHead = 0;
int queueCount = 0;
int pushTries = 0;
unsigned long lastPush = 0;

int waitingRooms = 0;      // requested, not sent to the Uno yet
int sentRooms = 0;         // sent to the Uno, waiting for ACK
unsigned long lastGoSent = 0;

bool robotIdle = false;
bool robotOnline = false;
bool robotFault = false;
unsigned long lastHeard = 0;

const int SCHEDULE_COUNT = sizeof(SCHEDULE) / sizeof(SCHEDULE[0]);
long lastRun[SCHEDULE_COUNT];

String rxLine;
unsigned long lastBlynkTry = 0;

// ---------- Function list ----------
void keepBlynkConnected();
void readRobot();
void handleRobotMessage(const String &line);
void requestRooms(int rooms);
void dispatch();
void checkSchedule();
void checkRobotOnline();
void queueUpdate(const String &status, const String &delivery,
                 const String &alert);
void pushUpdates();
String timeText();

// ---------- Commands from the dashboard ----------
BLYNK_WRITE(VP_COMMAND) {
  const int command = param.asInt();
  if (command >= 1 && command <= 3) {
    requestRooms(command);
  } else if (command == CMD_STOP) {
    waitingRooms = 0;
    sentRooms = 0;
    robotLink.print("STOP\n");
  } else if (command == CMD_RESET) {
    robotLink.print("RESET\n");
  }
}

// ---------- Setup and loop ----------
void setup() {
  Serial.begin(115200);
  // 256-byte buffer, so nothing is lost while an HTTPS call is running
  robotLink.begin(LINK_BAUD, SWSERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN,
                  false, 256);

  for (int i = 0; i < SCHEDULE_COUNT; i++) lastRun[i] = -1;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Blynk.config(BLYNK_AUTH_TOKEN);
  configTime(TIME_ZONE, "pool.ntp.org", "time.google.com");
}

void loop() {
  keepBlynkConnected();
  readRobot();
  checkRobotOnline();
  checkSchedule();
  dispatch();
  pushUpdates();
}

void keepBlynkConnected() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (Blynk.connected()) {
    Blynk.run();
  } else if (lastBlynkTry == 0 || millis() - lastBlynkTry >= 15000) {
    Blynk.connect(3000);
    lastBlynkTry = millis();
  }
}

// ---------- Deliveries ----------
void requestRooms(int rooms) {
  // Refuse the request when the robot cannot start. Otherwise the medicine
  // could go out hours later, as soon as somebody resets the robot.
  if (!robotOnline || robotFault) {
    const String reason = robotOnline ? "Robot needs a reset"
                                      : "Robot is not responding";
    queueUpdate(reason + ". Delivery not started", "",
                reason + ". Delivery not started");
    return;
  }

  waitingRooms |= rooms;
  if (!robotIdle) {
    queueUpdate("Robot is busy. Delivery is waiting", "", "");
  }
}

void dispatch() {
  if (!robotOnline || !robotIdle) return;

  if (sentRooms == 0 && waitingRooms != 0) {
    sentRooms = waitingRooms;
    waitingRooms = 0;
    lastGoSent = millis() - GO_RESEND_MS;    // send now
  }
  if (sentRooms != 0 && millis() - lastGoSent >= GO_RESEND_MS) {
    lastGoSent = millis();
    robotLink.print("GO," + String(sentRooms) + "\n");
  }
}

void checkSchedule() {
#if SCHEDULE_ENABLED
  const time_t now = time(nullptr);
  if (now < 1700000000) return;              // clock not set yet

  struct tm t;
  localtime_r(&now, &t);
  const long dayNumber = t.tm_year * 366L + t.tm_yday;

  for (int i = 0; i < SCHEDULE_COUNT; i++) {
    if (t.tm_hour == SCHEDULE[i].hour && t.tm_min == SCHEDULE[i].minute &&
        lastRun[i] != dayNumber) {
      lastRun[i] = dayNumber;
      queueUpdate("Scheduled delivery started", "", "");
      requestRooms(SCHEDULE[i].rooms);
    }
  }
#endif
}

// ---------- Messages from the Uno ----------
void readRobot() {
  while (robotLink.available()) {
    const char c = robotLink.read();
    if (c == '\n' || c == '\r') {
      if (rxLine.length() > 0) handleRobotMessage(rxLine);
      rxLine = "";
    } else if (rxLine.length() < 40) {
      rxLine += c;
    }
  }
}

void handleRobotMessage(const String &line) {
  Serial.println("Robot: " + line);

  const int comma = line.indexOf(',');
  const String name = comma < 0 ? line : line.substring(0, comma);
  const String value = comma < 0 ? String("") : line.substring(comma + 1);
  const String room = "room " + value;

  if (name == "ST") {
    robotIdle = value == "IDLE";
    robotFault = value == "FAULT";
    if (!robotOnline) {                        // first contact
      if (robotFault) queueUpdate("Stopped. Return to base, press Reset", "", "");
      else if (robotIdle) queueUpdate("Robot ready", "", "");
      else queueUpdate("Delivery in progress", "", "");
    }
    // Busy means the last GO was accepted, even if its ACK was lost.
    if (value == "BUSY") sentRooms = 0;
  } else if (name == "READY") {
    robotIdle = true;
    robotFault = false;
    queueUpdate("Robot ready", "", "");
  } else if (name == "ACK") {
    robotIdle = false;
    sentRooms = 0;
  } else if (name == "MOVE") {
    robotIdle = false;
    queueUpdate("Moving", "", "");
  } else if (name == "ARRIVE") {
    queueUpdate("Waiting for card, " + room, "", "");
  } else if (name == "OK") {
    queueUpdate("Card accepted, " + room,
                "Delivered to " + room + " at " + timeText(), "");
  } else if (name == "WRONG") {
    queueUpdate("Wrong card, " + room, "",
                "Wrong RFID card used at " + room);
  } else if (name == "MISSED") {
    queueUpdate("Missed, " + room,
                "Missed " + room + " at " + timeText(),
                "No card shown at " + room + ". Medicine not delivered");
  } else if (name == "HOME") {
    robotIdle = true;
    queueUpdate("Ready at base", "", "");
  } else if (name == "NOTBASE") {
    sentRooms = 0;
    queueUpdate("Place the robot on the base line, then press Reset", "",
                "Robot is not on the base line. Delivery cancelled");
  } else if (name == "FAULT") {
    robotIdle = false;
    robotFault = true;
    sentRooms = 0;
    waitingRooms = 0;
    queueUpdate("Stopped: " + value + ". Return to base, press Reset", "",
                "Robot stopped: " + value);
  } else if (name != "BUSY" && name != "CARD") {
    return;                                  // noise on the wire
  }

  lastHeard = millis();
  robotOnline = true;
}

void checkRobotOnline() {
  if (robotOnline && millis() - lastHeard >= ROBOT_TIMEOUT_MS) {
    robotOnline = false;
    robotIdle = false;
    waitingRooms = 0;
    sentRooms = 0;
    queueUpdate("Robot is not responding", "", "Robot is not responding");
  }
}

// ---------- Sending status to the main dashboard ----------
void queueUpdate(const String &status, const String &delivery,
                 const String &alert) {
  if (queueCount == QUEUE_SIZE) {            // full, drop the oldest
    queueHead = (queueHead + 1) % QUEUE_SIZE;
    queueCount--;
    pushTries = 0;
  }
  DashboardUpdate &slot = updates[(queueHead + queueCount) % QUEUE_SIZE];
  slot.status = status;
  slot.delivery = delivery;
  slot.alert = alert;
  queueCount++;
}

void pushUpdates() {
  if (queueCount == 0 || WiFi.status() != WL_CONNECTED) return;
  if (pushTries > 0 && millis() - lastPush < PUSH_RETRY_MS) return;

  DashboardUpdate &item = updates[queueHead];
  bool ok = true;

  // Alerts go first. Each part is cleared once sent, so a retry never
  // repeats a part that already worked.
  if (item.alert.length() > 0) {
    if (blynkApiGet(String("logEvent?token=") + MONITOR_AUTH_TOKEN +
                    "&code=" + ROBOT_EVENT +
                    "&description=" + urlEncode(item.alert))) {
      item.alert = "";
    } else {
      ok = false;
    }
  }

  if (item.status.length() > 0) {
    String query = String("batch/update?token=") + MONITOR_AUTH_TOKEN +
                   "&v14=" + urlEncode(item.status);
    if (item.delivery.length() > 0) {
      query += "&v15=" + urlEncode(item.delivery);
    }
    if (blynkApiGet(query)) item.status = "";
    else ok = false;
  }

  lastPush = millis();
  pushTries++;
  if (ok || pushTries >= PUSH_MAX_TRIES) {
    queueHead = (queueHead + 1) % QUEUE_SIZE;
    queueCount--;
    pushTries = 0;
  }
}

String timeText() {
  const time_t now = time(nullptr);
  if (now < 1700000000) return "unknown time";
  struct tm t;
  localtime_r(&now, &t);
  char text[20];
  strftime(text, sizeof(text), "%d %b %H:%M", &t);
  return String(text);
}
