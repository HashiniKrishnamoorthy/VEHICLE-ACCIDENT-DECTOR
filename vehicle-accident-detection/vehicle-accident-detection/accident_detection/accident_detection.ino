/*
 * Automatic Vehicle Accident Detection and Alert System (Auto Accident Indicator)
 *
 * B.Tech ECE Social Relevant Project, Sree Vidyanikethan Engineering College (2019-2023)
 * Team project, 5 members. Cleaned-up base code by Hashini Krishnamoorthy.
 *
 * Idea (from our report):
 *   A car braking hard on a normal road can lose at most about
 *   mu * g = 0.8 * 9.8 = 7.84 m/s of speed per second (about 28 km/h per second).
 *   If the GPS speed drops FASTER than that, something other than the brakes
 *   stopped the car, so we treat it as an accident.
 *
 * What it does:
 *   1. Reads speed and location from a GPS module every second.
 *   2. Detects a sudden, physically "impossible" speed drop.
 *   3. Sounds a buzzer and gives the driver 5 seconds to press CANCEL
 *      (to avoid false alarms).
 *   4. If not cancelled: sends an SMS with the location (Google Maps link),
 *      time and last speed, then places a voice call to the emergency number.
 *   5. SOS button: the driver can trigger the same alert manually.
 *   6. TRACK: send an SMS containing "TRACK" to the device and it replies
 *      with its current location (the vehicle-tracking feature from our first prototype).
 *
 * Hardware: Arduino Uno, NEO-6M GPS module, SIM800L/SIM900 GSM module,
 *           16x2 LCD (parallel), 2 push buttons, buzzer, LED.
 *           See CIRCUIT.md for wiring.
 *
 * Library: TinyGPSPlus (Mikal Hart), from Arduino IDE > Library Manager.
 *
 * IMPORTANT: the GSM module uses the Uno's hardware serial pins (D0/D1).
 * Disconnect the GSM TX/RX wires while uploading code.
 */

#include <TinyGPS++.h>
#include <SoftwareSerial.h>
#include <LiquidCrystal.h>

// ---------------- Configuration ----------------

// Set to 1 to test the logic with NO GPS/GSM hardware:
// speeds are simulated and the AT commands are printed to the Serial Monitor.
#define DEMO_MODE 0

// Emergency contact in international format. Never commit a real number to GitHub.
const char EMERGENCY_NUMBER[] = "+91XXXXXXXXXX";

const float MU            = 0.8;    // tyre-road friction coefficient (dry road)
const float G             = 9.8;    // gravity, m/s^2
const float MIN_SPEED_KMH = 20.0;   // ignore drops when the car was barely moving
const unsigned long CANCEL_WINDOW_MS = 5000;
const unsigned long CALL_DURATION_MS = 30000;

// Pins
const uint8_t GPS_RX_PIN   = 4;   // Arduino receives on D4  <- GPS TX
const uint8_t GPS_TX_PIN   = 3;   // Arduino sends on D3     -> GPS RX
const uint8_t CANCEL_PIN   = 2;   // push button to GND
const uint8_t SOS_PIN      = A1;  // push button to GND
const uint8_t BUZZER_PIN   = 5;
const uint8_t LED_PIN      = 6;

// LCD: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(12, 11, 10, 9, 8, 7);

// ---------------- Globals ----------------

TinyGPSPlus gps;
SoftwareSerial gpsSerial(GPS_RX_PIN, GPS_TX_PIN);

enum State { NORMAL, COUNTDOWN, REPORTED };
State state = NORMAL;

float prevSpeedKmh = 0;
unsigned long prevSpeedTime = 0;
bool havePrevSpeed = false;

float lastLat = 0, lastLng = 0, speedBeforeCrash = 0;
bool haveFix = false;
unsigned long countdownStart = 0;

char lineBuf[64];
uint8_t lineLen = 0;

// ---------------- LCD helper ----------------

void show(const char* line1, const char* line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

// ---------------- GSM helpers ----------------

// Wait until the GSM module replies with `expected`, or time out.
bool waitFor(const char* expected, unsigned long timeoutMs) {
#if DEMO_MODE
  (void)expected; (void)timeoutMs;
  return true;
#else
  size_t matched = 0;
  size_t len = strlen(expected);
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    while (Serial.available()) {
      char c = Serial.read();
      matched = (c == expected[matched]) ? matched + 1 : (c == expected[0] ? 1 : 0);
      if (matched == len) return true;
    }
  }
  return false;
#endif
}

void gsmCommand(const char* cmd, const char* expected, unsigned long timeoutMs) {
  Serial.println(cmd);
  waitFor(expected, timeoutMs);
}

void gsmInit() {
  show("Finding GSM", "module...");
  while (true) {                          // keep trying until the module answers
    Serial.println("AT");
    if (waitFor("OK", 1000)) break;
  }
  gsmCommand("ATE0", "OK", 1000);         // echo off
  show("Finding", "network...");
  while (true) {
    Serial.println("AT+CPIN?");
    if (waitFor("READY", 1000)) break;
  }
  gsmCommand("AT+CMGF=1", "OK", 1000);           // SMS text mode
  gsmCommand("AT+CNMI=2,2,0,0,0", "OK", 1000);   // push incoming SMS to serial
  show("GSM ready", "");
  delay(1000);
}

void printLocation() {
  Serial.print("https://maps.google.com/?q=");
  Serial.print(lastLat, 6);
  Serial.print(",");
  Serial.println(lastLng, 6);
}

void startSms(const char* number) {
  Serial.print("AT+CMGS=\"");
  Serial.print(number);
  Serial.println("\"");
  waitFor(">", 2000);
}

void endSms() {
  Serial.write(26);                       // Ctrl+Z sends the message
  waitFor("OK", 10000);
}

void sendAccidentSms(bool manual) {
  startSms(EMERGENCY_NUMBER);
  Serial.println(manual ? "SOS ALERT (manual)" : "ACCIDENT ALERT");
  Serial.println("Possible accident detected. Please send help.");
  if (haveFix) {
    Serial.print("Location: ");
    printLocation();
  } else {
    Serial.println("Location: GPS fix not available");
  }
  Serial.print("Speed before alert: ");
  Serial.print(speedBeforeCrash, 1);
  Serial.println(" km/h");
  if (gps.time.isValid()) {
    char t[24];
    snprintf(t, sizeof(t), "Time (UTC): %02d:%02d:%02d",
             gps.time.hour(), gps.time.minute(), gps.time.second());
    Serial.println(t);
  }
  endSms();
}

void sendTrackingSms() {
  startSms(EMERGENCY_NUMBER);
  Serial.println("Vehicle Tracking Alert:");
  if (haveFix) {
    Serial.print("Current location: ");
    printLocation();
  } else {
    Serial.println("GPS fix not available yet");
  }
  endSms();
}

void placeCall() {
  Serial.print("ATD");
  Serial.print(EMERGENCY_NUMBER);
  Serial.println(";");
  delay(CALL_DURATION_MS);                // let the call ring / connect
  Serial.println("ATH");                  // hang up
}

// ---------------- Incoming SMS commands ----------------

void checkIncomingCommands() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      lineBuf[lineLen] = '\0';
      if (lineLen > 0 && strstr(lineBuf, "TRACK") != NULL) {
        show("Tracking request", "Sending location");
        sendTrackingSms();
        show("System ready", "");
      }
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    }
  }
}

// ---------------- GPS / speed ----------------

#if DEMO_MODE
// Simulated speeds (km/h), one per second: the car speeds up, cruises,
// then drops from 72 to 30 km/h in one second, faster than braking allows.
const float demoSpeeds[] = {0, 15, 30, 45, 60, 70, 72, 72, 30, 0, 0, 0};
const uint8_t demoCount = sizeof(demoSpeeds) / sizeof(demoSpeeds[0]);
uint8_t demoIndex = 0;
unsigned long lastDemoTick = 0;
#endif

// Returns true when a new speed reading is available.
bool readSpeed(float& speedKmh) {
#if DEMO_MODE
  if (millis() - lastDemoTick < 1000) return false;
  lastDemoTick = millis();
  speedKmh = demoSpeeds[demoIndex];
  if (demoIndex < demoCount - 1) demoIndex++;
  lastLat = 13.628800; lastLng = 79.419200;   // sample location (Tirupati)
  haveFix = true;
  return true;
#else
  while (gpsSerial.available()) gps.encode(gpsSerial.read());
  if (gps.location.isValid()) {
    lastLat = gps.location.lat();
    lastLng = gps.location.lng();
    haveFix = true;
  }
  if (gps.speed.isUpdated() && gps.speed.isValid()) {
    speedKmh = gps.speed.kmph();
    return true;
  }
  return false;
#endif
}

// Core detection rule from the report.
bool isAccident(float prevKmh, float currKmh, float dtSec) {
  if (prevKmh < MIN_SPEED_KMH) return false;
  if (dtSec < 0.5 || dtSec > 2.0) return false;      // skip gaps in GPS data
  float maxNaturalDropKmh = MU * G * dtSec * 3.6;    // m/s -> km/h
  return (prevKmh - currKmh) > maxNaturalDropKmh;
}

// ---------------- Alert flow ----------------

void startCountdown(float speedKmh) {
  speedBeforeCrash = speedKmh;
  countdownStart = millis();
  state = COUNTDOWN;
  digitalWrite(LED_PIN, HIGH);
}

void report(bool manual) {
  digitalWrite(BUZZER_PIN, LOW);
  show("Sending alert...", manual ? "SOS" : "Accident");
  sendAccidentSms(manual);
  show("SMS sent", "Calling...");
  placeCall();
  show("Alert sent", "Help is notified");
  state = REPORTED;
}

void handleCountdown() {
  unsigned long elapsed = millis() - countdownStart;

  // Beep on/off every 250 ms
  digitalWrite(BUZZER_PIN, (elapsed / 250) % 2 == 0 ? HIGH : LOW);

  int secondsLeft = (elapsed >= CANCEL_WINDOW_MS) ? 0 : (int)((CANCEL_WINDOW_MS - elapsed) / 1000) + 1;
  char line2[17];
  snprintf(line2, sizeof(line2), "Cancel in %ds  ", secondsLeft % 10);
  lcd.setCursor(0, 0);
  lcd.print("ACCIDENT ALERT! ");
  lcd.setCursor(0, 1);
  lcd.print(line2);

  if (digitalRead(CANCEL_PIN) == LOW) {   // driver is OK
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_PIN, LOW);
    show("Alert cancelled", "Drive safe");
    delay(2000);
    show("System ready", "");
    havePrevSpeed = false;
    state = NORMAL;
    return;
  }

  if (elapsed >= CANCEL_WINDOW_MS) report(false);
}

// ---------------- Setup / loop ----------------

void setup() {
  pinMode(CANCEL_PIN, INPUT_PULLUP);
  pinMode(SOS_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  lcd.begin(16, 2);
  show("Accident Alert", "System starting");
  delay(1500);

  Serial.begin(9600);                     // GSM module (or Serial Monitor in DEMO_MODE)
  gpsSerial.begin(9600);                  // GPS module

  gsmInit();
  show("System ready", DEMO_MODE ? "(demo mode)" : "");
}

void loop() {
  checkIncomingCommands();

  float speedKmh;
  if (readSpeed(speedKmh) && state == NORMAL) {
    unsigned long now = millis();
    if (havePrevSpeed) {
      float dt = (now - prevSpeedTime) / 1000.0;
      if (isAccident(prevSpeedKmh, speedKmh, dt)) startCountdown(prevSpeedKmh);
    }
    prevSpeedKmh = speedKmh;
    prevSpeedTime = now;
    havePrevSpeed = true;

    if (state == NORMAL) {
      char line[17];
      snprintf(line, sizeof(line), "Speed:%4d km/h ", (int)speedKmh);
      lcd.setCursor(0, 1);
      lcd.print(line);
    }
  }

  if (state == NORMAL && digitalRead(SOS_PIN) == LOW) {
    speedBeforeCrash = prevSpeedKmh;
    report(true);
  }

  if (state == COUNTDOWN) handleCountdown();

  // After an alert, hold the SOS button for 2 seconds to reset
  if (state == REPORTED && digitalRead(SOS_PIN) == LOW) {
    delay(2000);
    if (digitalRead(SOS_PIN) == LOW) {
      digitalWrite(LED_PIN, LOW);
      havePrevSpeed = false;
      state = NORMAL;
      show("System ready", "");
    }
  }
}
