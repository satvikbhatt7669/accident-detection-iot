/*
  Accident Detection & Alert System - Embedded IoT Project
  Board   : ESP32 DevKit
  Sensors : MPU6050 (accelerometer/gyro), NEO-6M GPS
  Comms   : SIM800L GSM module (SMS alert)
  Output  : Buzzer, Cancel button (to stop false alarms)

  Libraries (Arduino Library Manager):
    - Adafruit MPU6050 (+ Adafruit Unified Sensor, Adafruit BusIO)
    - TinyGPSPlus (Mikal Hart)

  Wiring:
    MPU6050   SDA -> GPIO 21, SCL -> GPIO 22, VCC -> 3.3V
    NEO-6M    TX  -> GPIO 32 (ESP32 RX1), RX -> GPIO 33
    SIM800L   TX  -> GPIO 16 (ESP32 RX2), RX -> GPIO 17
              (power from separate 3.7-4.2V, 2A supply; common GND)
    Buzzer    -> GPIO 18
    Cancel button -> GPIO 27 to GND (internal pull-up)
*/

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <TinyGPSPlus.h>

// ---------- CONFIG ----------
const char* EMERGENCY_NUMBER = "+91XXXXXXXXXX";  // change this
const float IMPACT_G         = 3.0;   // crash threshold in g
const float TILT_LIMIT_DEG   = 60.0;  // rollover threshold
const unsigned long CANCEL_WINDOW = 10000;  // 10 s to cancel

#define BUZZER_PIN  18
#define CANCEL_PIN  27
#define GPS_RX      32
#define GPS_TX      33
#define GSM_RX      16
#define GSM_TX      17

Adafruit_MPU6050 mpu;
TinyGPSPlus gps;
HardwareSerial gpsSerial(1);
HardwareSerial gsm(2);

// ---------- GSM HELPERS ----------
void gsmCmd(const String& cmd, unsigned long wait = 1000) {
  gsm.println(cmd);
  delay(wait);
  while (gsm.available()) Serial.write(gsm.read());
}

void sendSMS(const String& text) {
  gsmCmd("AT");
  gsmCmd("AT+CMGF=1");  // text mode
  gsm.print("AT+CMGS=\"");
  gsm.print(EMERGENCY_NUMBER);
  gsm.println("\"");
  delay(1000);
  gsm.print(text);
  delay(300);
  gsm.write(26);        // Ctrl+Z to send
  delay(5000);
  Serial.println("\nSMS sent");
}

// ---------- GPS ----------
void feedGPS(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    while (gpsSerial.available()) gps.encode(gpsSerial.read());
  }
}

String locationLink() {
  if (gps.location.isValid()) {
    return "https://maps.google.com/?q=" +
           String(gps.location.lat(), 6) + "," +
           String(gps.location.lng(), 6);
  }
  return "Location unavailable (no GPS fix)";
}

// ---------- ACCIDENT HANDLING ----------
bool cancelledByUser() {
  unsigned long start = millis();
  while (millis() - start < CANCEL_WINDOW) {
    // beep pattern while counting down
    digitalWrite(BUZZER_PIN, (millis() / 250) % 2);
    if (digitalRead(CANCEL_PIN) == LOW) {
      digitalWrite(BUZZER_PIN, LOW);
      return true;
    }
    while (gpsSerial.available()) gps.encode(gpsSerial.read());
  }
  digitalWrite(BUZZER_PIN, LOW);
  return false;
}

void handleAccident(float g, float tilt) {
  Serial.printf("# ACCIDENT SUSPECTED! g=%.2f tilt=%.1f\n", g, tilt);

  if (cancelledByUser()) {
    Serial.println("# Alert cancelled by user");
    return;
  }

  feedGPS(1500);  // refresh GPS data
  String msg = "ACCIDENT ALERT! Impact: " + String(g, 1) +
               "g. Location: " + locationLink();
  sendSMS(msg);
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(CANCEL_PIN, INPUT_PULLUP);

  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  gsm.begin(9600, SERIAL_8N1, GSM_RX, GSM_TX);

  if (!mpu.begin()) {
    Serial.println("MPU6050 not found. Check wiring.");
    while (true) delay(1000);
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_16_G);
  mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);

  Serial.println("# System ready. Monitoring...");
  // CSV header: copy the rows from Serial Monitor into logs.csv
  Serial.println("time_ms,ax_g,ay_g,az_g,total_g,tilt_deg,lat,lng,event");
}

// ---------- LOOP ----------
void loop() {
  while (gpsSerial.available()) gps.encode(gpsSerial.read());

  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  float ax = a.acceleration.x / 9.81;
  float ay = a.acceleration.y / 9.81;
  float az = a.acceleration.z / 9.81;

  float totalG = sqrt(ax * ax + ay * ay + az * az);
  float tilt   = atan2(sqrt(ax * ax + ay * ay), az) * 180.0 / PI;

  bool impact   = totalG > IMPACT_G;
  bool rollover = fabs(tilt) > TILT_LIMIT_DEG;

  // Crash = strong impact, or moderate impact followed by rollover
  bool crash = impact || (totalG > 2.0 && rollover);

  // CSV log every 500 ms (and on every crash event)
  static unsigned long lastLog = 0;
  if (crash || millis() - lastLog >= 500) {
    lastLog = millis();
    bool fix = gps.location.isValid();
    Serial.printf("%lu,%.2f,%.2f,%.2f,%.2f,%.1f,%.6f,%.6f,%s\n",
                  millis(), ax, ay, az, totalG, tilt,
                  fix ? gps.location.lat() : 0.0,
                  fix ? gps.location.lng() : 0.0,
                  crash ? "ACCIDENT" : "NORMAL");
  }

  if (crash) {
    handleAccident(totalG, tilt);
    delay(5000);  // debounce after an event
  }

  delay(50);  // ~20 Hz sampling
}
