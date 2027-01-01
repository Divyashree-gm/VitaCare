// Copy this file to cards.h and enter your own RFID card UIDs.
// To find a UID: open Serial Monitor (9600 baud, ESP8266 unplugged from
// pins 0 and 1), tap a card while the robot is idle and read the CARD line.
// cards.h is in .gitignore, so your real UIDs stay off GitHub.
#ifndef CARDS_H
#define CARDS_H

struct PatientCard {
  byte size;     // number of UID bytes: 4 or 7
  byte uid[7];
};

// One card per room, in room order.
const PatientCard ROOM_CARDS[NUM_ROOMS] = {
  {4, {0x11, 0x22, 0x33, 0x44}},   // room 1 patient
  {4, {0x55, 0x66, 0x77, 0x88}},   // room 2 patient
};

#endif
