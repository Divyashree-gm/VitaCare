# VitaCare

**IoT Patient Health Monitoring System with Medicine Delivery Robot**

VitaCare monitors a patient's vital signs and delivers medicine to the patient's room. An ESP8266 NodeMCU sends sensor readings and alerts to a Blynk dashboard. An Arduino Uno robot follows a line to each room, checks the patient's RFID card and opens the correct medicine compartment.

## Project status

| Part | Status |
|---|---|
| Line following, fat line detection, servo compartments, buzzer and LED | Robot built. Updated code being retested after the RFID rewiring |
| RFID patient authentication | Code complete, hardware testing in progress |
| Robot link to Blynk, scheduling | Code complete, hardware testing in progress |
| Health monitoring node | Code complete, hardware testing in progress |

## Features

**Health monitoring**
- Heart rate and SpO2 from a MAX30100
- ECG signal and loose electrode check from an AD8232
- Room temperature and humidity from a DHT11
- Phone alerts with patient and room details when a reading stays outside its limit for 10 seconds

**Medicine delivery robot**
- Starts from a dashboard button or a daily schedule
- Counts fat black lines to find each room
- Opens a compartment only for the RFID card assigned to that room
- Reports wrong cards and missed deliveries, then returns to the base
- Stops and reports a fault if it gets stuck or cannot find the next line

## How it works

```mermaid
flowchart LR
    S[MAX30100, AD8232, DHT11] --> H[ESP8266: health_monitor]
    H <--> B[Blynk dashboard and phone alerts]
    B <--> W[ESP8266: robot_wifi]
    W <-->|Serial, 9600 baud| U[Arduino Uno: robot_uno]
    U --> M[Motors, servos, buzzer, LED]
    R[IR sensors, RC522 RFID] --> U
```

The track is a closed loop: base line, room 1 line, room 2 line, then the base line again.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Travelling: delivery requested
    Travelling --> WaitForCard: requested room reached
    WaitForCard --> CompartmentOpen: correct card
    WaitForCard --> Travelling: no card for 60 s
    CompartmentOpen --> Travelling: closes after 10 s
    Travelling --> Idle: back at base
    Travelling --> Fault: stuck or lost
    Fault --> Idle: reset on base line
```

## Hardware

- Arduino Uno
- 2 x ESP8266 NodeMCU
- MAX30100, AD8232 and DHT11 sensor modules
- RC522 RFID reader and one card per patient
- 2 x IR line sensors and 2 x servo motors
- L298N or similar dual motor driver, 2 DC motors and a chassis
- Buzzer, LED, resistors and a battery supply

See [docs/wiring.md](docs/wiring.md) for every connection.

## Folder structure

```
VitaCare/
├── health_monitor/   ESP8266: sensors, alerts, dashboard buttons
├── robot_uno/        Arduino Uno: line following, RFID, servos
├── robot_wifi/       ESP8266 on the robot: Blynk link and schedule
└── docs/             Wiring and Blynk setup
```

## Setup in Arduino IDE

1. Install the **esp8266** board package (3.1.2). Add this URL under *File > Preferences > Additional boards manager URLs*:
   `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
2. Install these from the Library Manager: **Blynk**, **MAX30100lib** (OXullo Intersecans), **DHT sensor library** and **Adafruit Unified Sensor** (Adafruit), **MFRC522** (GithubCommunity).
3. Set up the dashboard with [docs/blynk_setup.md](docs/blynk_setup.md).
4. Create your private files:
   - In `health_monitor` and `robot_wifi`, copy `secrets.example.h` to `secrets.h` and fill it in.
   - In `robot_uno`, copy `cards.example.h` to `cards.h` and enter your card UIDs.
5. Upload each sketch:

| Sketch | Board setting |
|---|---|
| `robot_uno` | Arduino Uno (unplug the wires on pins 0 and 1 first) |
| `robot_wifi` | NodeMCU 1.0 (ESP-12E Module) |
| `health_monitor` | NodeMCU 1.0 (ESP-12E Module) |

## Testing the robot without Wi-Fi

Leave the ESP8266 unplugged from pins 0 and 1. Open Serial Monitor at 9600 baud with the line ending set to *Newline*, then type:

| Command | Action |
|---|---|
| `GO,1` | Deliver to room 1 |
| `GO,2` | Deliver to room 2 |
| `GO,3` | Deliver to both rooms |
| `STOP` | Stop the motors |
| `RESET` | Clear a fault, with the robot on the base line |

Tap a card while the robot is idle to print its UID.

## Settings to tune

Each sketch keeps its settings in `config.h`.

- `MOTOR_SPEED`: lower it if the robot overshoots the line
- `TRAVEL_TIMEOUT_MS`: raise it if two fat lines are more than 60 seconds apart
- `SERVO1_CLOSED`, `SERVO2_CLOSED`, `SERVO_OPEN`: match your compartment doors
- `SCHEDULE`: delivery times and rooms
- `HEART_RATE_LOW`, `SPO2_LOW` and the other alert limits

## Limitations

- This is a student prototype, not a medical device. The alert limits are demo values.
- The DHT11 measures the room, not the patient's body temperature.
- "Delivered" means the correct card was shown and the compartment opened. No sensor confirms that the medicine was taken.
- The robot has no obstacle sensor.
- The dashboard Stop button depends on Wi-Fi. Keep a power switch on the robot for emergencies.
- RFID UIDs can be copied, so they are suitable for a demo and not for real patient security.

## Author

**Divyashree G M**, B.E. Electronics and Communication Engineering, Bangalore Institute of Technology
