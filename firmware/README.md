# Bouncing Lights — firmware

ESP32 firmware (PlatformIO, Arduino framework) for up to 16 bouncing-light units:
Feetech **STS3215** bus servos + **WS2815** LEDs, configured from a phone.

## Build & flash

PlatformIO CLI is installed at `~/.platformio/penv/bin/pio` (or use the VS Code PlatformIO extension).

```bash
cd firmware
pio run -t upload        # firmware
pio run -t uploadfs      # web page (data/www → LittleFS)
pio device monitor       # serial log, 115200 baud
```

⚠️ `uploadfs` replaces the whole filesystem, so it **resets saved settings** (calibration included).
Use the API (`GET /api/settings`) to back them up first.

## First use

1. Power on and join the Wi-Fi network **BouncingLights** (password in `include/config.h`, default `bouncing123`. Change it before installing).
2. Open the page that pops up, or go to `http://192.168.4.1` / `http://bouncinglights.local`.
3. **Servo IDs:** every new STS3215 ships as ID 1. Connect **one servo at a time**, use *Scan bus*, then *Change ID* so unit 1 → ID 1, unit 2 → ID 2, … unit 16 → ID 16.
4. Set **Units** to how many are connected.
5. **Calibrate** each unit: press *Stop*, pick the unit, set the angle to 0 and move *Upright offset* until the stick is vertical. Check ±90°, and tick *Reversed* if needed.
6. Press *Start*.

## Hardware pins (`include/config.h`)

| Signal | Default | Notes |
|---|---|---|
| Servo bus RX / TX | GPIO 18 / 19 | Matches the Waveshare "Servo Driver with ESP32" board. For a DevKit + bus adapter, change these to match your wiring |
| Servo bus echo | off | Set `SERVO_BUS_ECHO 1` if your half-duplex circuit echoes TX back onto RX |
| LED data | GPIO 4 | Through a 74AHCT125 level shifter + 330 Ω resistor to the first WS2815 DI |

Servo IDs are `FIRST_SERVO_ID + unit index` (unit 1 = ID 1).

## How it works

| File | Role |
|---|---|
| `src/StsBus.*` | Minimal STS protocol driver: ping, read/write registers, sync-write positions, change ID |
| `src/Motion.*` | 50 Hz motion engine. Each unit follows a cycle: swing A→B (cosine ease) → pause → swing B→A → pause. Modes are per-unit time offsets (wave, rolling, random) or inversion (alternate). Output is slew-limited (gentle soft-start after boot) and sent to all servos in one sync-write packet; one unit is polled per tick for status |
| `src/Lights.*` | FastLED effects: solid, per-unit, rainbow, follow-angle, flash-at-end |
| `src/Settings.*` | Settings struct ↔ JSON, saved to LittleFS `/settings.json` 2 s after the last change |
| `src/Web.*` | Wi-Fi AP (+ optional home Wi-Fi), captive portal, mDNS, OTA, JSON API |
| `src/main.cpp` | Wiring it together; runs servo-bus jobs (scan, change ID) from the main loop |
| `data/www/index.html` | The phone web page (no external dependencies) |
| `data/www/sim.html` | 3D lights simulator (see below) |

## Simulator

`data/www/sim.html` draws the units in 3D and runs **the same motion and light maths as the firmware** (`Motion.cpp`, `Lights.cpp`) at the same 50 Hz tick, with the same slew limit. Use it to design patterns without hardware.

- **Standalone:** open the file in any browser. It starts with 8 demo units.
- **On the controller:** open `http://bouncinglights.local/sim.html`, or tap *Simulator* on the main page. It loads the controller's settings. *Send to controller* applies the pattern you designed (modes, timing, angles, colours, unit count) without touching calibration, Wi-Fi or Start/Stop.
- Controls: play/pause, restart, speed ¼×–4×, camera presets (angled, along chain, front, top), drag to orbit, scroll or pinch to zoom.
- Not time-locked to the real units. Rainbow hues are a close approximation of FastLED's.

When you change the motion or light maths in the firmware, update the copy in `sim.html` too.

**Threading:** the web server runs in its own task. Shared state is guarded by `app.lock`, and only the main loop talks on the servo bus. Web requests queue bus jobs.

## API

| Method | Path | Body / result |
|---|---|---|
| GET | `/api/settings` | all settings |
| POST | `/api/settings` | partial JSON, e.g. `{"motionMode":"wave","swingMs":3000}`. Per-unit: `{"units":[{}, {"centerOffset":20}]}` |
| GET | `/api/status` | per-unit online, angle, load, voltage, temperature, plus network info |
| POST | `/api/unit/goto` | `{"unit":0,"angle":45}` (only while `running` is false) |
| POST | `/api/servo/scan` | starts a scan of IDs 0–20 → poll `/api/servo/job` |
| POST | `/api/servo/change-id` | `{"from":1,"to":2}` → poll `/api/servo/job` |
| GET | `/api/servo/job` | `{"busy":false,"result":{…}}` |
| POST | `/api/save` | write settings to flash now |

Motion modes: `sync`, `wave`, `alternate`, `rolling`, `random`. Light modes: `solid`, `perUnit`, `rainbow`, `angle`, `flash`.

## Status

Compiles (`pio run`). Bus protocol and timing are **not yet tested on real hardware**. That's phase 1 in `../PLAN.md`.
