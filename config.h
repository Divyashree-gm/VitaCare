// VitaCare robot Wi-Fi link: pins, schedule and settings (ESP8266 NodeMCU)
#ifndef CONFIG_H
#define CONFIG_H

// ---------- Serial link to the Uno ----------
#define LINK_RX_PIN  D5   // from Uno pin 1 (TX), through a voltage divider
#define LINK_TX_PIN  D6   // to Uno pin 0 (RX)
#define LINK_BAUD    9600

// ---------- Delivery schedule (24-hour clock) ----------
#define SCHEDULE_ENABLED 1
#define TIME_ZONE        "IST-5:30"   // India

struct ScheduleEntry {
  int hour;
  int minute;
  int rooms;    // 1 = room 1, 2 = room 2, 3 = both rooms
};

const ScheduleEntry SCHEDULE[] = {
  { 9,  0, 3},
  {21,  0, 3},
};

// ---------- Timing (milliseconds) ----------
#define ROBOT_TIMEOUT_MS   15000UL   // no message from the Uno
#define GO_RESEND_MS       3000UL
#define PUSH_RETRY_MS      5000UL
#define PUSH_MAX_TRIES     3

// ---------- Blynk ----------
#define VP_COMMAND         V0        // on the robot device
#define CMD_STOP           8
#define CMD_RESET          9
#define ROBOT_EVENT        "robot_alert"   // event on the monitor device

#endif
