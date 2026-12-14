# Automatic Vehicle Accident Detection & Alert System (Arduino + GPS + GSM)

A device that detects a road accident from GPS speed data and automatically sends the location to an emergency contact by SMS, then places a voice call. It is built on an Arduino Uno with a GPS module, a GSM module, and a 16x2 LCD.

> B.Tech ECE Social Relevant Project ("Auto Accident Indicator"), Sree Vidyanikethan Engineering College (2019–2023).
> Team project, 5 members, under the supervision of Dr. T.V.S. Gowtham Prasad.
> This repo holds a cleaned-up version of our base code and circuit, shared for learning.

## The problem

Many road accident deaths happen because help arrives late. Victims are often unable to call anyone or explain where they are.

## How the detection works

A car braking hard on a normal road loses speed at most at **μ × g = 0.8 × 9.8 = 7.84 m/s²**, which is about **28 km/h per second**.

The GPS reports the vehicle's speed every second. If the speed drops **faster than braking alone could cause**, some other force stopped the car, so the system treats it as an accident.

| Speed change in 1 second | Result |
| --- | --- |
| 72 → 45 km/h (hard braking) | Normal |
| 72 → 30 km/h | Accident |
| 60 → 0 km/h | Accident |
| 15 → 0 km/h | Ignored (car was barely moving) |

## Alert flow

```
GPS speed every second
        |
        v
Drop faster than 28 km/h per second? --no--> keep monitoring
        |
       yes
        v
Buzzer + LED, LCD shows "ACCIDENT ALERT! Cancel in 5s"
        |
        v
CANCEL pressed within 5 s? --yes--> alert cancelled (false alarm)
        |
        no
        v
SMS to emergency contact: location (Google Maps link), time, last speed
        |
        v
Voice call to emergency contact
```

**Other features**
- **SOS button:** the driver can send the same alert manually.
- **TRACK:** send an SMS containing `TRACK` to the device, and it replies with its current location. This was the vehicle-tracking feature in our first prototype.

## Repo layout

```
vehicle-accident-detection/
├── accident_detection/
│   └── accident_detection.ino   # Arduino code
├── wokwi/
│   ├── diagram.json             # circuit for the online simulator (demo mode)
│   └── libraries.txt
├── CIRCUIT.md                   # parts list, wiring tables, power notes
└── README.md
```

## Run it on real hardware

1. Build the circuit from [CIRCUIT.md](CIRCUIT.md).
2. In Arduino IDE Library Manager, install **TinyGPSPlus** (Mikal Hart).
3. Open `accident_detection/accident_detection.ino` and set `EMERGENCY_NUMBER` to your test number.
4. Disconnect the GSM wires on D0/D1, upload to the **Arduino Uno**, then reconnect them.
5. Wait for a GPS fix outdoors. The LCD shows your speed while you drive.

## Try it without hardware (demo mode)

Set `#define DEMO_MODE 1`. The code then simulates a drive that speeds up to 72 km/h and suddenly drops to 30 km/h, and it prints the SMS and call commands to the Serial Monitor instead of sending them.

To run it in your browser with the free [Wokwi](https://wokwi.com) simulator:

1. Create a new **Arduino Uno** project.
2. Paste the code (with `DEMO_MODE 1`) into `sketch.ino`, and replace `diagram.json` and `libraries.txt` with the files from the `wokwi/` folder.
3. Press play. After about 8 seconds the alert starts. Press **CANCEL** to stop it, or wait and watch the alert SMS appear in the Serial Monitor. Type `TRACK` in the Serial Monitor to test location tracking.

## Limitations and future work

- GSM and GPS need coverage. Tunnels and remote roads are a problem, so an RF/FM fallback was proposed in our report.
- GPS speed updates once per second, so very short impacts are best confirmed with an accelerometer (e.g. ADXL335).
- Possible additions: an accelerometer and the airbag signal for a second confirmation, a camera, and alerts to the nearest hospital and police station.

## Team

K. Hashini, M. Tharun, M. Avinash Reddy, M. Kamakshi Nischitha, M. Chandrasekhar
