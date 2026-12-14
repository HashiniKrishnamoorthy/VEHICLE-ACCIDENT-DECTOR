# Circuit: Automatic Vehicle Accident Detection System

## Components

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | Arduino Uno | |
| 1 | NEO-6M GPS module (with antenna) | Breakout boards with an onboard regulator run on 5V |
| 1 | SIM800L or SIM900 GSM module + SIM card | SIM with SMS and calling enabled, PIN lock off |
| 1 | Power supply for GSM | SIM800L: 3.7–4.2V, able to give 2A bursts (e.g. a Li-ion cell or a buck converter) |
| 1 | 16x2 LCD (parallel, HD44780) | |
| 1 | 10k potentiometer | LCD contrast |
| 2 | Push buttons | CANCEL and SOS |
| 1 | Active buzzer | |
| 1 | LED + 220 Ω resistor | Alert indicator |
| 2 | Resistors 1k + 2k | Voltage divider for the SIM800L RX pin |

## Wiring

**GPS module (SoftwareSerial)**

| GPS pin | Arduino |
| --- | --- |
| VCC | 5V |
| GND | GND |
| TX | **D4** |
| RX | **D3** |

**GSM module (hardware Serial)**

| GSM pin | Connect to |
| --- | --- |
| VCC | External 3.7–4.2V supply (+) |
| GND | Supply (−) **and** Arduino GND (common ground) |
| TXD | Arduino **D0 (RX)** |
| RXD | Arduino **D1 (TX)** through a 1k/2k divider (SIM800L logic is ~2.8V) |

Disconnect D0 and D1 while uploading code. The USB upload uses the same pins.

**LCD 16x2**

| LCD pin | Connect to |
| --- | --- |
| VSS | GND |
| VDD | 5V |
| V0 | 10k pot middle pin (pot ends to 5V and GND) |
| RS | **D12** |
| RW | GND |
| E | **D11** |
| D4, D5, D6, D7 | **D10, D9, D8, D7** |
| A (backlight +) | 5V through 220 Ω |
| K (backlight −) | GND |

**Buttons, buzzer, LED**

| Part | Arduino |
| --- | --- |
| CANCEL button | **D2** ↔ GND (uses internal pull-up) |
| SOS button | **A1** ↔ GND (uses internal pull-up) |
| Buzzer + | **D5** (buzzer − to GND) |
| LED | **D6** → 220 Ω → LED → GND |

## Block diagram

```
   GPS (NEO-6M) --TX--> D4 |                | D12,D11,D10-D7 --> LCD 16x2
                <--RX-- D3 |                |
                           |  Arduino Uno   | D5 --> Buzzer
   GSM (SIM800L) --TX--> D0|                | D6 --> LED
                 <--RX-- D1| (via divider)  |
                           |                | D2 <-- CANCEL button
                           |                | A1 <-- SOS button
```

## Notes

- The GSM module needs a strong supply. If it keeps restarting while sending an SMS, the supply cannot deliver enough current.
- Test outdoors or near a window. The GPS needs a clear view of the sky to get its first fix, which can take a few minutes.
- Set `EMERGENCY_NUMBER` in the code to your test number. Do not push a real phone number to GitHub.
