# bouncing-lights

## Project overview

A physical kinetic light installation. No code yet; the plan is still in progress.

### Concept (decided)
- **Controller:** an ESP32 that serves a web page for settings and configuration.
- **Units:** bouncing light units connected in series (daisy-chained) to the controller.
- **Each unit:** an RGB light mounted on top of a stick. A motor at the bottom of the stick swings it through a half circle (rotating around the X axis, moving in the YZ plane).
- **Motion cycle:** swing to one side → stop for 2 s → swing back to the start point (and repeat).

### Requirements (decided)
- Up to **16 units**, **50 cm** cable between units (~8 m chain).
- **25 cm wooden stick**; a tiny **addressable LED** inside a **ping-pong ball** as diffuser.
- Motion: **full 180°**, lying on one side → upright → lying on the other side. **3 s per swing**, **2 s pause** (both configurable).
- Multiple selectable **motion modes**; LED **colour is changeable**.
- **Outdoor** installation → weatherproofing required; print in ASA/PETG, never PLA.
- **Mains powered** (wall plug). Motor noise doesn't matter.
- The user has a 3D printer and soldering tools.

### Hardware (decided)
- **Motor: Feetech STS3215 12 V bus servos** (true daisy chain, each servo has an ID 1–16). Confirmed by the user on 2026-12-08; do not suggest standard servos + PCA9685 again.

### Proposed (awaiting user confirmation) — full details in PLAN.md
- 12 V single power rail; WS2815 12 V LEDs.
- 4-core cable per hop: 12V, GND, LED DATA, SERVO BUS.

## Key files
- `PLAN.md`: the full project plan (architecture, parts list, firmware design, build phases, open decisions). Update it when decisions change.
- `firmware/`: ESP32 firmware (PlatformIO + Arduino framework). `firmware/README.md` covers the architecture, pins and API.

## Firmware
- Build: `cd firmware && ~/.platformio/penv/bin/pio run`. Upload: `pio run -t upload`. Web page: `pio run -t uploadfs`.
- Libraries: FastLED, ArduinoJson 7, ESP32Async/ESPAsyncWebServer. The STS servo protocol is our own driver (`src/StsBus.*`), not Feetech's SCServo library.
- Hardware pins and limits live in `firmware/include/config.h`. Runtime settings live in `src/Settings.*` and are saved to LittleFS as `/settings.json`.
- **Only the main loop may talk on the servo bus.** Web handlers queue bus jobs (`app.job`). Shared state is guarded by `AppLock`.
- Motion is shaped in firmware: cosine ease, 50 Hz sync-write, slew-limited. The servos' own speed/acc are set to 0 (unlimited).
- Web page files go in `firmware/data/www/`, so they're served from `/www/` and `settings.json` is never exposed. The page must stay dependency-free (no CDN): phones connect to the ESP32's access point, which has no internet.
- `uploadfs` wipes saved settings. Mention this whenever telling the user to run it.
- `firmware/data/www/sim.html` is a 3D simulator that mirrors the firmware's motion profile (`Motion.cpp`) and light effects (`Lights.cpp`). **Any change to motion or light maths, constants or modes must be made in both places.** The settings JSON keys are shared between the firmware, `index.html` and `sim.html`.
- After changing firmware, run `pio run` to confirm it compiles. The web page can be tested in a browser against a mock of the JSON API.

## Instructions

Standing instructions from the user. Add new ones here as they're given.

- Keep this file up to date: whenever the user gives a lasting instruction, preference, or project decision, add it to this file.
