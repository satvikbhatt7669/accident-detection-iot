# Accident Detection and Alert System using Embedded IoT

An ESP32 based system that detects a vehicle crash or rollover and automatically sends an SMS with the GPS location to an emergency contact.

**Author:** Satvik Bhatt (Roll No. 2300320230051)
**Guide:** Neredimalli Jagdeep
**Domain:** Embedded Systems and IoT

## Components
| Component | Purpose |
|-----------|---------|
| ESP32 DevKit | Main controller |
| MPU6050 | Impact and tilt (rollover) detection |
| NEO-6M GPS | Location tracking |
| SIM800L GSM | SMS alert |
| Buzzer | Local warning |
| Push button | Cancel false alarm |

## Pin Connections
| Module | Pin | ESP32 |
|--------|-----|-------|
| MPU6050 | SDA / SCL | GPIO 21 / 22 |
| NEO-6M | TX / RX | GPIO 32 / 33 |
| SIM800L | TX / RX | GPIO 16 / 17 |
| Buzzer | + | GPIO 18 |
| Cancel button | one leg | GPIO 27 (other leg to GND) |

The SIM800L needs a separate 3.7-4.2V, 2A supply with a common GND.

## How It Works
1. The MPU6050 is sampled about 20 times per second; total acceleration (g) and tilt are calculated.
2. An accident is detected if impact > 3g, or impact > 2g with tilt > 60 degrees.
3. The buzzer sounds for 10 seconds; pressing the button cancels the alert.
4. If not cancelled, the GPS location is read and an SMS with a Google Maps link is sent.

## Files
- `accident_detection.ino` - main ESP32 code
- `logs.csv` - sample log (time, acceleration, tilt, GPS, event)
- `README.md` - this file

## Libraries Required
- Adafruit MPU6050 (with Adafruit Unified Sensor and BusIO)
- TinyGPSPlus

## How to Run
1. Open `accident_detection.ino` in Arduino IDE.
2. Select board: ESP32 Dev Module.
3. Set `EMERGENCY_NUMBER` in the code.
4. Upload and open Serial Monitor at 115200 baud.
