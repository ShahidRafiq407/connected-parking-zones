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
