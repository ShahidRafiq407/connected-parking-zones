# Connected Parking Zones

ESP32 firmware for a two-zone parking system. Zone A reads entry and exit sensors and controls a servo gate. The design uses Firebase to share occupancy information with the second zone.

**Full build guide:** wiring, parts list, firmware notes and bench photos are in the [complete Connected Parking Zones guide on SMB Robotics](https://smbrobotic.com/robotics-build-guides/connected-parking-zones/).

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

## Components

| Component | Use | Verified model or detail |
| --- | --- | --- |
| Two ESP32 development controllers | Run independent entry/gate and parking-space monitoring logic | Each zone has its own esp32dev PlatformIO project. |
| Two infrared detectors | Observe entry and exit at the Zone A gate | Separate digital inputs. |
| Gate servo | Moves Zone A's prototype barrier | One servo control output. |
| Five ultrasonic sensors | Check five individual spaces in Zone B | One trigger and one echo per space. Exact sensor model is undocumented. |
| Five status LEDs | Report the state of the corresponding spaces | One output per space. |
| 20 × 4 character LCD | Displays Zone B occupancy information | I²C address 0x27. |
| Firestore data store | Shares state between the two zone controllers | Use a dedicated demonstration backend and separate configuration. |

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

## Release notes

- The source records code for two separate controllers. The per-zone pin maps must not be combined into one physical board.
- Build Zone A and Zone B as separate PlatformIO projects. Copy each example configuration to project_config.h in its include directory and use a dedicated Firebase demo project.
- The Zone A source assigns GPIO17 to the entry IR input and to the fifth ultrasonic echo. Resolve the duplicate assignment for a combined build.

## Source files

- [source/firmware/zone-a/.gitignore](source/firmware/zone-a/.gitignore)
- [source/firmware/zone-a/include/project_config.example.h](source/firmware/zone-a/include/project_config.example.h)
- [source/firmware/zone-a/platformio.ini](source/firmware/zone-a/platformio.ini)
- [source/firmware/zone-a/src/main.cpp](source/firmware/zone-a/src/main.cpp)
- [source/firmware/zone-b/.gitignore](source/firmware/zone-b/.gitignore)
- [source/firmware/zone-b/include/project_config.example.h](source/firmware/zone-b/include/project_config.example.h)
- [source/firmware/zone-b/platformio.ini](source/firmware/zone-b/platformio.ini)
- [source/firmware/zone-b/src/main.cpp](source/firmware/zone-b/src/main.cpp)

## Built by SMB Robotics

This project was built and tested by [SMB Robotics](https://smbrobotic.com/), an engineering team in Pakistan. Browse more open builds in our [ESP32 project ideas we have actually built](https://smbrobotic.com/esp32-project-ideas/). Need a custom version? See our [custom robotics services](https://smbrobotic.com/custom-robotics-services/) and [custom PCB design services](https://smbrobotic.com/custom-pcb-design-services/).
