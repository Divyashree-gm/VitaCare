/*
  VitaCare medicine delivery robot: Arduino Uno

  Follows a line, counts fat black lines to find each room, checks the
  patient's RFID card and opens that room's medicine compartment.

  Serial protocol (9600 baud, one message per line)
    Received:  GO,<mask>   1 = room 1, 2 = room 2, 3 = both rooms
               STOP        stop the motors
               RESET       robot is back on the base line, clear the fault
    Sent:      READY  ACK,<mask>  BUSY  NOTBASE  ST,<state>
               MOVE  ARRIVE,<room>  OK,<room>  WRONG,<room>
               MISSED,<room>  HOME  FAULT,<reason>  CARD,<uid>

  You can test without the ESP8266 by typing these in Serial Monitor
  with the line ending set to "Newline".
*/
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include "config.h"
#include "cards.h"

enum RobotState : byte {
  IDLE,        // waiting at the base
  LEAVING,     // driving off a fat line
  FOLLOWING,   // following the thin line
  SETTLING,    // stopped at a room, short pause
  WAIT_CARD,   // beeping, waiting for the patient's card
  OPEN,        // compartment open
  CLOSING,     // compartment closing
  FAULT        // stopped, needs RESET
};

MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);
Servo servo1;
Servo servo2;

RobotState state = IDLE;
unsigned long stateStart = 0;

byte roomMask = 0;          // rooms still to visit on this trip
byte lineCount = 0;         // fat lines reached since leaving the base
bool atBase = false;        // set when the robot finishes a loop or is reset

bool bothBlack = false;
unsigned long bothBlackSince = 0;
unsigned long notBlackSince = 0;

bool buzzerOn = false;
unsigned long buzzerTimer = 0;
unsigned long wrongBeepUntil = 0;
bool wrongBeep = false;

unsigned long lastRfidPoll = 0;
unsigned long lastHeartbeat = 0;

char rxLine[16];
byte rxLength = 0;

// ---------- Function list ----------
void setState(RobotState next);
void rotateMotor(int rightSpeed, int leftSpeed);
void followLine(bool right, bool left);
void closeCompartments();
void openCompartment(byte room);
void stopBuzzer();
void updateBuzzer();
bool rfidAnswers();
bool readCard();
bool cardMatchesRoom(byte room);
void printUid();
void handleLineReached();
void handleCard();
void enterFault(const __FlashStringHelper *reason);
void readCommands();
void runCommand(const char *command);
void sendEvent(const __FlashStringHelper *name, int value);
void sendHeartbeat();

// ---------- Setup ----------
void setup() {
  pinMode(RIGHT_ENABLE_PIN, OUTPUT);
  pinMode(RIGHT_IN1_PIN, OUTPUT);
  pinMode(RIGHT_IN2_PIN, OUTPUT);
  pinMode(LEFT_ENABLE_PIN, OUTPUT);
  pinMode(LEFT_IN1_PIN, OUTPUT);
  pinMode(LEFT_IN2_PIN, OUTPUT);
  rotateMotor(0, 0);

  pinMode(IR_RIGHT_PIN, INPUT);
  pinMode(IR_LEFT_PIN, INPUT);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  servo1.attach(SERVO1_PIN);
  servo2.attach(SERVO2_PIN);
  closeCompartments();

  Serial.begin(LINK_BAUD);
  SPI.begin();
  rfid.PCD_Init();
  delay(500);

  if (!rfidAnswers()) {
    enterFault(F("RFID"));              // check the reader's wiring
  } else {
    setState(IDLE);
    Serial.println(F("READY"));
  }
}

// ---------- Main loop (no delay() calls, so STOP always works) ----------
void loop() {
  readCommands();
  sendHeartbeat();

  const unsigned long now = millis();
  const bool right = digitalRead(IR_RIGHT_PIN) == HIGH;
  const bool left = digitalRead(IR_LEFT_PIN) == HIGH;

  // Track how long both sensors have been on, or off, a fat line.
  if (right && left) {
    if (!bothBlack) {
      bothBlack = true;
      bothBlackSince = now;
    }
  } else if (bothBlack) {
    bothBlack = false;
    notBlackSince = now;
  }

  switch (state) {
    case IDLE:
      // Tapping a card here prints its UID, for filling in cards.h
      if (readCard()) printUid();
      break;

    case LEAVING:
      followLine(right, left);
      if (!bothBlack && now - notBlackSince >= LINE_CLEAR_MS &&
          now - stateStart >= LINE_CLEAR_MS) {
        setState(FOLLOWING);
      } else if (now - stateStart >= LEAVE_TIMEOUT_MS) {
        enterFault(F("STUCK"));
      }
      break;

    case FOLLOWING:
      if (bothBlack && now - bothBlackSince >= LINE_CONFIRM_MS) {
        handleLineReached();
      } else if (now - stateStart >= TRAVEL_TIMEOUT_MS) {
        enterFault(F("LOST"));
      } else {
        followLine(right, left);
      }
      break;

    case SETTLING:
      if (now - stateStart >= SETTLE_MS) {
        digitalWrite(LED_PIN, HIGH);
        buzzerOn = true;
        buzzerTimer = now;
        digitalWrite(BUZZER_PIN, HIGH);
        setState(WAIT_CARD);
      }
      break;

    case WAIT_CARD:
      updateBuzzer();
      handleCard();
      break;

    case OPEN:
      if (now - stateStart >= OPEN_MS) {
        closeCompartments();
        digitalWrite(LED_PIN, LOW);
        setState(CLOSING);
      }
      break;

    case CLOSING:
      if (now - stateStart >= CLOSE_MS) {
        Serial.println(F("MOVE"));
        setState(LEAVING);
      }
      break;

    case FAULT:
      break;
  }
}

void setState(RobotState next) {
  state = next;
  stateStart = millis();
}

// ---------- Route ----------
void handleLineReached() {
  lineCount++;

  if (lineCount > NUM_ROOMS) {          // back at the base
    rotateMotor(0, 0);
    roomMask = 0;
    atBase = true;
    setState(IDLE);
    Serial.println(F("HOME"));
    return;
  }

  if (roomMask & (1 << (lineCount - 1))) {
    rotateMotor(0, 0);
    sendEvent(F("ARRIVE"), lineCount);
    setState(SETTLING);
  } else {
    setState(LEAVING);                  // no delivery here, drive past
  }
}

void handleCard() {
  const byte room = lineCount;

  if (readCard()) {
    if (cardMatchesRoom(room)) {
      stopBuzzer();
      openCompartment(room);
      roomMask &= ~(1 << (room - 1));
      sendEvent(F("OK"), room);
      setState(OPEN);
      return;
    }
    wrongBeep = true;
    wrongBeepUntil = millis() + WRONG_BEEP_MS;
    digitalWrite(BUZZER_PIN, HIGH);
    sendEvent(F("WRONG"), room);
  }

  if (millis() - stateStart >= CARD_TIMEOUT_MS) {
    stopBuzzer();
    digitalWrite(LED_PIN, LOW);
    roomMask &= ~(1 << (room - 1));
    sendEvent(F("MISSED"), room);
    setState(CLOSING);                  // compartment was never opened
  }
}

void enterFault(const __FlashStringHelper *reason) {
  rotateMotor(0, 0);
  closeCompartments();
  stopBuzzer();
  digitalWrite(LED_PIN, LOW);
  roomMask = 0;
  atBase = false;
  setState(FAULT);
  Serial.print(F("FAULT,"));
  Serial.println(reason);
}

// ---------- RFID ----------
bool rfidAnswers() {
  const byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  return version != 0x00 && version != 0xFF;
}

bool readCard() {
  if (millis() - lastRfidPoll < RFID_POLL_MS) return false;
  lastRfidPoll = millis();

  if (!rfid.PICC_IsNewCardPresent()) return false;
  if (!rfid.PICC_ReadCardSerial()) return false;
  rfid.PICC_HaltA();                    // one read per tap
  return true;
}

bool cardMatchesRoom(byte room) {
  const PatientCard &card = ROOM_CARDS[room - 1];
  return rfid.uid.size == card.size &&
         memcmp(rfid.uid.uidByte, card.uid, card.size) == 0;
}

void printUid() {
  Serial.print(F("CARD,"));
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();
}

// ---------- Compartments ----------
void closeCompartments() {
  servo1.write(SERVO1_CLOSED);
  servo2.write(SERVO2_CLOSED);
}

void openCompartment(byte room) {
  if (room == 1) servo1.write(SERVO_OPEN);
  if (room == 2) servo2.write(SERVO_OPEN);
}

// ---------- Buzzer ----------
void stopBuzzer() {
  buzzerOn = false;
  wrongBeep = false;
  digitalWrite(BUZZER_PIN, LOW);
}

void updateBuzzer() {
  const unsigned long now = millis();

  if (wrongBeep) {                      // one long beep for a wrong card
    if ((long)(now - wrongBeepUntil) < 0) return;
    wrongBeep = false;
    buzzerOn = false;
    buzzerTimer = now;
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }

  const unsigned long period = buzzerOn ? BEEP_ON_MS : BEEP_OFF_MS;
  if (now - buzzerTimer >= period) {
    buzzerOn = !buzzerOn;
    buzzerTimer = now;
    digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
  }
}

// ---------- Commands from the ESP8266 ----------
void readCommands() {
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (rxLength > 0) {
        rxLine[rxLength] = '\0';
        rxLength = 0;
        runCommand(rxLine);
      }
    } else if (rxLength < sizeof(rxLine) - 1) {
      rxLine[rxLength++] = c;
    } else {
      rxLength = 0;                     // too long, throw it away
    }
  }
}

void runCommand(const char *command) {
  if (strcmp(command, "STOP") == 0) {
    enterFault(F("STOPPED"));
    return;
  }

  if (strcmp(command, "RESET") == 0) {
    if (state != FAULT && state != IDLE) {
      Serial.println(F("BUSY"));
    } else if (!bothBlack) {
      Serial.println(F("NOTBASE"));
    } else {
      rfid.PCD_Init();
      if (!rfidAnswers()) {
        enterFault(F("RFID"));
        return;
      }
      atBase = true;
      setState(IDLE);
      Serial.println(F("READY"));
    }
    return;
  }

  if (strncmp(command, "GO,", 3) == 0) {
    const int mask = atoi(command + 3);
    if (mask < 1 || mask >= (1 << NUM_ROOMS)) return;

    if (state != IDLE) {
      Serial.println(F("BUSY"));
      return;
    }
    if (!atBase && !bothBlack) {
      Serial.println(F("NOTBASE"));
      return;
    }
    roomMask = mask;
    lineCount = 0;
    atBase = false;
    sendEvent(F("ACK"), mask);
    Serial.println(F("MOVE"));
    setState(LEAVING);
  }
}

void sendEvent(const __FlashStringHelper *name, int value) {
  Serial.print(name);
  Serial.print(',');
  Serial.println(value);
}

void sendHeartbeat() {
  if (millis() - lastHeartbeat < HEARTBEAT_MS) return;
  lastHeartbeat = millis();
  Serial.print(F("ST,"));
  if (state == IDLE) Serial.println(F("IDLE"));
  else if (state == FAULT) Serial.println(F("FAULT"));
  else Serial.println(F("BUSY"));
}

// ---------- Motors ----------
void followLine(bool right, bool left) {
  if (right == left) rotateMotor(MOTOR_SPEED, MOTOR_SPEED);   // straight
  else if (right) rotateMotor(-MOTOR_SPEED, MOTOR_SPEED);     // turn right
  else rotateMotor(MOTOR_SPEED, -MOTOR_SPEED);                // turn left
}

void rotateMotor(int rightSpeed, int leftSpeed) {
  digitalWrite(RIGHT_IN1_PIN, rightSpeed > 0 ? HIGH : LOW);
  digitalWrite(RIGHT_IN2_PIN, rightSpeed < 0 ? HIGH : LOW);
  digitalWrite(LEFT_IN1_PIN, leftSpeed > 0 ? HIGH : LOW);
  digitalWrite(LEFT_IN2_PIN, leftSpeed < 0 ? HIGH : LOW);
  analogWrite(RIGHT_ENABLE_PIN, abs(rightSpeed));
  analogWrite(LEFT_ENABLE_PIN, abs(leftSpeed));
}
