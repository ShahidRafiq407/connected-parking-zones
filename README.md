# Connected Parking Zones

ESP32 firmware for a two-zone parking system. Zone A reads entry and exit sensors and controls a servo gate. The design uses Firebase to share occupancy information with the second zone.

**Stage** · Zone firmware

## System overview

```mermaid
flowchart TD
    n0["Zone A infrared sensors"] --> n1["ESP32 gate and occupancy logic"]
    n1["ESP32 gate and occupancy logic"] --> n2["Firebase shared state"]
    n2["Firebase shared state"] --> n3["Zone B status display"]
```

## Project notes

- Zone A handles the local sensors and gate timing.
- The separate Zone B firmware reads shared parking information and presents it on a local display.

## Pin assignments

| Board | Signal | Pin | Notes |
| --- | --- | --- | --- |
| Zone A ESP32 | Entry infrared sensor | GPIO17 | Input. |
| Zone A ESP32 | Exit infrared sensor | GPIO16 | Input. |
| Zone A ESP32 | Gate servo | GPIO15 | Control signal. |
| Zone B ESP32 | Ultrasonic trigger 1–5 | GPIO13, 27, 33, 18, 5 | Ordered by parking spot index in firmware. |
| Zone B ESP32 | Ultrasonic echo 1–5 | GPIO12, 26, 32, 23, 17 | Matches the trigger order. |
| Zone B ESP32 | Status LED 1–5 | GPIO14, 25, 19, 4, 2 | Matches the sensor order. |
| Zone B ESP32 | LCD I²C data | GPIO21 | Explicit Wire.begin configuration. |
| Zone B ESP32 | LCD I²C clock | GPIO22 | Explicit Wire.begin configuration. LCD address 0x27. |

## Setup and verification

1. Test Zone A entry and exit detection and the bench gate independently. Check that adjusting the gate does not affect sensor feedback.
2. Test each Zone B sensor and its matching status indicator in firmware order. Then verify the display count with multiple occupied spaces.
3. Test cloud-state synchronization separately using a clean demonstration backend before tying the two zones together.

## Configuration notes

- Pin references: Zone A src/main.cpp, SHA-256 prefix d5843217a7a5. Zone B src/main.cpp, prefix e65de787e09c.
- The Zone B numbered signals correspond to a fixed array order. They are on a separate controller from Zone A. No deployment credentials or endpoints are included.
