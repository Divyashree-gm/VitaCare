# Wiring

Connect all grounds together: Uno, ESP8266, motor driver, sensors and battery.

## Robot: Arduino Uno

| Part | Uno pin |
|---|---|
| Motor driver ENA (right motor) | 6 |
| Right motor IN1, IN2 | 7, 8 |
| Motor driver ENB (left motor) | 5 |
| Left motor IN1, IN2 | 9, A0 |
| Right IR sensor OUT | A1 |
| Left IR sensor OUT | A2 |
| Servo 1 signal (room 1) | 2 |
| Servo 2 signal (room 2) | 3 |
| LED, with a 220 ohm resistor | 4 |
| Buzzer | A3 |
| RC522 SDA (SS) | 10 |
| RC522 MOSI | 11 |
| RC522 MISO | 12 |
| RC522 SCK | 13 |
| RC522 RST | A4 |

- Remove the ENA and ENB jumpers on an L298N, otherwise speed control does not work.
- Power the RC522 from **3.3 V**. 5 V can damage it. Its signal pins are also rated for 3.3 V, so a level shifter on SS, MOSI, SCK and RST is the safe choice.
- Power the servos from a separate 5 V supply. Servo current can reset the Uno.
- The IR sensors must read HIGH on black.

## Robot: Uno to ESP8266

| Uno | ESP8266 | Note |
|---|---|---|
| Pin 1 (TX) | D5 | Through a voltage divider |
| Pin 0 (RX) | D6 | Through a 1k resistor |
| GND | GND | Required |

The Uno sends 5 V and the ESP8266 accepts 3.3 V, so use this divider:

```
Uno pin 1 ---[1k]---+--- ESP8266 D5
                    |
                  [2k]
                    |
                   GND
```

Unplug pins 0 and 1 whenever you upload to the Uno or use its Serial Monitor.

## Health monitor: ESP8266

| Part | ESP8266 pin |
|---|---|
| MAX30100 SDA | D2 |
| MAX30100 SCL | D1 |
| AD8232 OUTPUT | A0 |
| AD8232 LO+ | D5 |
| AD8232 LO- | D6 |
| DHT11 DATA | D7 |

- Power all three modules from 3.3 V.
- Some MAX30100 boards pull SDA and SCL up to 1.8 V, and the ESP8266 then cannot find the sensor. The usual fix is to disconnect the onboard pull-ups and add 4.7k resistors from SDA and SCL to 3.3 V.
- **Safety:** run this board from a battery or power bank while ECG electrodes are on a person. Do not connect it to a laptop that is charging or to any mains-powered equipment.
