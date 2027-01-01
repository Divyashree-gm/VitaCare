// VitaCare robot: pins and settings for the Arduino Uno
#ifndef CONFIG_H
#define CONFIG_H

// ---------- Motor driver ----------
#define RIGHT_ENABLE_PIN 6   // PWM
#define RIGHT_IN1_PIN    7
#define RIGHT_IN2_PIN    8
#define LEFT_ENABLE_PIN  5   // PWM
#define LEFT_IN1_PIN     9
#define LEFT_IN2_PIN     A0  // moved from 10 (RFID needs 10 to 13)

// ---------- IR line sensors (HIGH = black) ----------
#define IR_RIGHT_PIN     A1  // moved from 12
#define IR_LEFT_PIN      A2  // moved from 11

// ---------- Compartment servos ----------
#define SERVO1_PIN       2   // room 1
#define SERVO2_PIN       3   // room 2

// ---------- Indicators ----------
#define LED_PIN          4
#define BUZZER_PIN       A3  // moved from 13

// ---------- RC522 RFID (SPI: 11 MOSI, 12 MISO, 13 SCK) ----------
#define RFID_SS_PIN      10
#define RFID_RST_PIN     A4

// ---------- Route ----------
// Closed loop: base line -> room 1 line -> room 2 line -> base line
#define NUM_ROOMS        2

// ---------- Motion ----------
#define MOTOR_SPEED      180  // 0 to 255. Tune for your motors and battery.

// ---------- Servo angles ----------
#define SERVO1_CLOSED    5
#define SERVO2_CLOSED    3
#define SERVO_OPEN       90

// ---------- Timing (milliseconds) ----------
#define LINE_CONFIRM_MS     30     // both sensors black this long = fat line
#define LINE_CLEAR_MS       150    // both-black gone this long = line cleared
#define SETTLE_MS           2000   // stop before asking for the card
#define CARD_TIMEOUT_MS     60000UL
#define OPEN_MS             10000UL // time to take the medicine
#define CLOSE_MS            1000
#define LEAVE_TIMEOUT_MS    5000   // stuck on a fat line
#define TRAVEL_TIMEOUT_MS   60000UL // no fat line found. Raise for long tracks.
#define BEEP_ON_MS          200
#define BEEP_OFF_MS         500
#define WRONG_BEEP_MS       1000
#define RFID_POLL_MS        100
#define HEARTBEAT_MS        5000

// Serial link to the robot's ESP8266
#define LINK_BAUD           9600

#endif
