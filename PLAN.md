# Bouncing Lights — Project Plan

## 1. Requirements (from the user)

| Item | Value |
|---|---|
| Units | Up to 16, daisy-chained, 50 cm apart (~8 m total chain) |
| Stick | 25 cm wooden stick |
| Light | Tiny addressable LED inside a ping-pong ball (diffuser) |
| Motion | Full 180°: lying on one side → upright → lying on the other side |
| Timing | 3 s per swing, 2 s pause at each end (both configurable) |
| Motion modes | Several selectable modes (sync, wave, …) |
| Color | Changeable (per unit, effects) |
| Environment | **Outdoor** |
| Power | Mains (wall plug) |
| Noise | Not a concern |
| Tools available | 3D printer, soldering tools |

## 2. Recommended architecture: one 12 V rail, true series chain

```
 Mains ──► [12 V 10 A outdoor PSU] ──fuse──┐
                                           │
 ┌─────────── Controller box (IP65) ───────┴───────────┐
 │  12V→5V buck ─► ESP32                               │
 │  ESP32 UART ─► half-duplex bus circuit ─► SERVO BUS │
 │  ESP32 GPIO ─► 74AHCT125 (3.3→5V) ─► LED DATA       │
 └──────────────────────┬──────────────────────────────┘
                        │ 4-core cable: 12V · GND · LED DATA · SERVO BUS
                        ▼
   [Unit 1] ──50 cm──► [Unit 2] ──50 cm──► … ──► [Unit 16]
                                                    │
                    (optional 12V/GND power injection at the far end)
```

Every hop carries the same 4 wires. Each unit:
- **taps** 12 V, GND and the servo bus (all servos share the bus; each has its own ID 1–16)
- **passes the LED data through its LED** (in at the LED's DI, out of DO to the next unit).

### Why this setup
- **Bus servos** (each has an ID and they share one data wire) are the only servo type that truly chains in series. Standard hobby servos need their own signal wire running back to the controller.
- **12 V everywhere:** the 12 V bus servos and the 12 V LEDs (WS2815) share one supply, and 12 V loses far less to voltage drop over 8 m than 5 V does.
- **Position feedback:** bus servos report their position, load and temperature, so the web page can show a jammed or overheating unit.

## 3. Hardware choices

### 3.1 Motor — Feetech STS3215 (12 V version) bus servo ✅ decided
- 360° magnetic encoder with 4096 steps, so a full 180° is no problem (many standard servos only reach about 170°).
- Built-in speed and acceleration control, so moves are smooth with no extra work.
- **Load is tiny:** about 10 g of stick plus about 5 g of ball and LED, at 25 cm, is roughly 0.25 kg·cm at horizontal. The 30 kg·cm rating is huge overkill, but it leaves plenty of margin for wind gusts and is what makes the chain possible.
- 3 s for 180° is 60°/s, which is slow and well within its range.
- ⚠️ It is **not waterproof**, so the housing has to keep it dry (§3.5).

**Budget alternative (not recommended):** 16 cheap waterproof standard servos plus a PCA9685 16-channel board in the controller box. That saves about $150–200, but you need a 16-signal multi-core cable or star wiring. It is no longer a series chain and there is no feedback.

### 3.2 Light — WS2815 (12 V addressable)
- 1–3 pixels cut from a WS2815 strip (144 LEDs/m strips give small segments) sit inside each ping-pong ball.
- The 50 cm gaps between pixels are fine, because every pixel regenerates the data signal.
- On a 1-pixel-per-unit chain, tie the backup data input (BI) to GND.
- Brightness: fine at dusk and at night. Nothing this small is very visible in direct sun.

### 3.3 Controller
- **ESP32:**
  - **Option A:** an ESP32 board that has a bus-servo interface built in (for example, Waveshare's "Servo Driver with ESP32", which supports STS/SCS servos). Check the current specs before buying.
  - **Option B:** ESP32-DevKitC plus the Waveshare Bus Servo Adapter (or a 74HC126 half-duplex circuit).
- 12 V→5 V buck converter, 74AHCT125 level shifter, and a 330 Ω series resistor on the LED data line.
- An IP65 junction box with cable glands.

### 3.4 Power
- **Power budget:**
  - servos ≈ 0.2–0.4 A each while moving with this light load, so up to about 5–6 A if all 16 move at once
  - LEDs are negligible.
- **Supply:** a **12 V 10 A (120 W) outdoor-rated** unit (Mean Well HLG-120H-12, LPV-150-12, or similar IP67). The alternative is an indoor supply kept somewhere dry, with only 12 V running outside.
- **Wiring:**
  - 10 A fuse on the supply output
  - 470–1000 µF capacitor at each unit
  - 18 AWG (or 16 AWG) power wires
  - optional power injection at the far end of the chain.
- Plug into a **GFCI/RCD-protected** outdoor socket.

### 3.5 Outdoor build (3D-printed)
- **Material:** **ASA** (best UV resistance) or PETG. **Not PLA**: it softens and warps in sun.
- **Unit housing:**
  - the servo sits inside, with the shaft pointing horizontally (the stick swings in a vertical plane)
  - a printed hub clamps the stick onto the servo horn
  - a **drip cap / labyrinth** over the shaft opening
  - a drain hole at the bottom
  - a ground stake or base plate.
- **Connectors:** IP67/IP68 4-pin connectors (for example SP13 or M12) for cable in and cable out. Or seal pigtails with adhesive heat-shrink.
- **Stick:** seal it with exterior varnish. Run the wires in a routed groove or a drilled channel.
- **Ping-pong ball:** glue it to a printed cap on the stick and seal it with silicone. Coat the LED PCB with conformal coating.
- ⚠️ **Main reliability risk: wire flex at the pivot.** The stick swings about 8,600 times a day.
  - Use high-strand **silicone wire**.
  - Route it along the rotation axis, so it **twists** rather than **bends**, with a service loop.
  - Plan a 48 h+ bench burn-in.
  - The wires going up the stick are 12 V, GND, DI and DO, so 4 thin wires.

## 4. Firmware

**Stack:** PlatformIO with the Arduino framework (my default; switch to ESP-IDF if you prefer).

| Part | Library / approach |
|---|---|
| Servo bus | Feetech `SCServo` library (SyncWritePosEx for all units at once) |
| LEDs | FastLED (WS2815 uses WS2812-style timing) |
| Web server | ESPAsyncWebServer + WebSocket for live control |
| Settings | ArduinoJson + `Preferences`/LittleFS (survive reboot) |
| Network | Its own Wi-Fi access point with a captive portal; can optionally join home Wi-Fi; reachable as `bouncinglights.local` (mDNS); firmware updates over Wi-Fi (OTA) |

### 4.1 Motion engine
- Each unit has a state machine: `TO_SIDE_A → PAUSE → TO_SIDE_B → PAUSE`.
- A global clock plus a **per-unit phase offset** makes the modes possible.
- The servo's own speed and acceleration settings give an ease-in/ease-out "bounce" feel.
- Per-unit calibration (upright offset, end trims, reversed direction) is stored on the ESP32.
- **Safe start:** on boot, move slowly to home. If a servo reports an overload, stop that unit and flag it in the UI.

**Motion modes:**
1. **Sync:** all units move together.
2. **Wave:** each unit starts slightly after the previous one, so a wave runs down the line.
3. **Alternate:** odd and even units move in opposite directions.
4. **Domino:** one unit at a time, passing the move along the chain.
5. **Bounce-back:** the wave runs to the end, then reverses.
6. **Random:** random start times within limits.

Global settings: swing time (default 3 s), pause (default 2 s), angle limits, and the number of active units.

### 4.2 Light modes
- **Solid:** one colour, or a colour per unit.
- **Rainbow:** the rainbow spread across the chain, slowly rotating.
- **Angle → colour:** colour follows the stick angle.
- **Flash:** a colour change or flash at each endpoint.
- **Breathing:** slow brightness pulse during pauses.
- Global settings: brightness, plus an optional on/off schedule (time from the internet when on home Wi-Fi) or a dusk sensor.

### 4.3 Web page
- **Live dashboard:** each unit's status (angle, load, temperature, error).
- Pick the motion mode and light mode, and adjust timing, colours and brightness.
- **Setup tools:**
  - assign a servo ID (connect one servo at a time)
  - calibrate each unit (nudge to upright and to the end points)
  - test individual units.
- Back up and restore settings as JSON.

## 5. Project layout (planned)

```
bouncing-lights/
├── CLAUDE.md
├── PLAN.md
├── firmware/            PlatformIO project (see firmware/README.md)
│   ├── include/config.h pins, limits, Wi-Fi name
│   ├── src/             motion engine, LED effects, servo bus, web/API
│   ├── data/www/        web UI (index.html) + 3D simulator (sim.html) → LittleFS
│   └── platformio.ini
├── hardware/
│   ├── cad/             unit housing, stick hub, ball cap, controller box (STEP/STL)
│   └── wiring/          schematics, cable pinout
└── docs/                build guide, calibration, BOM
```

## 6. Phases

1. **Bench prototype:** ESP32, 1 servo and 1 LED. Confirm the servo talks over the bus, the 180° range, the 3 s timing and the easing.
2. **Firmware core:** servo bus driver, LED driver, motion engine with modes, settings storage. ✅ First version written; compiles, not yet hardware-tested.
3. **Web UI:** dashboard, settings, ID assignment, calibration. ✅ First version written; tested against a mock API.
4. **Mechanical design:** print the unit housing, stick hub and ball cap. Test-fit, then spray-test for water.
5. **3-unit chain:** wire with the real cable at 50 cm spacing. Check data integrity and the flex-loop design.
6. **Full 16-unit chain (8 m):**
   - measure the voltage drop at the far end
   - test the servo bus at the chosen speed (if it's unreliable, lower the baud rate, for example to 500 k)
   - run a 48 h burn-in.
7. **Weatherproofing and outdoor soak test:** rain and sun for a few days.
8. **Install**, then a final calibration.

## 7. Rough parts list (16 units)

| Item | Qty | Est. cost (USD) |
|---|---|---|
| Feetech STS3215 12 V bus servo | 16 (+1 spare) | ~$300 |
| ESP32 controller (with bus-servo interface) | 1 | ~$20 |
| WS2815 strip, 144/m, 1 m | 1 | ~$20 |
| Ping-pong balls (white, matte) | 20 | ~$5 |
| 12 V 10 A outdoor PSU | 1 | ~$35–50 |
| 4-core outdoor cable 18 AWG + thin signal pair | 10 m | ~$20 |
| IP67 4-pin connector pairs | 17 | ~$35 |
| ASA filament | 1 kg | ~$25 |
| Silicone wire, caps, level shifter, fuse, buck, IP65 box, glands, heat-shrink | — | ~$40 |
| 25 cm wooden sticks (dowels), exterior varnish | 16 | ~$10 |
| **Total** | | **≈ $510–530** |

## 8. Open decisions
- [x] Servo: **STS3215 12 V bus servos** (decided 2026-12-08)
- [x] Firmware framework: PlatformIO + Arduino (skeleton written 2026-12-08, see `firmware/`)
- [ ] Pixels per unit: 1 or 2–3
- [ ] Controller board: an ESP32 with built-in bus-servo interface, or a DevKit plus an adapter
- [ ] Optional: dusk sensor and/or schedule
