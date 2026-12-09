#pragma once
// Compile-time hardware configuration. Runtime settings live in Settings.h.

// ---- Servo bus (Feetech STS3215, half-duplex UART) ----
// Defaults match the Waveshare "Servo Driver with ESP32" board (direction is
// switched automatically by its circuit). Change for a DevKit + adapter.
#define SERVO_RX_PIN 18
#define SERVO_TX_PIN 19
#define SERVO_BAUD 1000000  // STS3215 factory default. Lower it for long chains.
// Set to 1 if your half-duplex circuit echoes transmitted bytes back to RX.
#define SERVO_BUS_ECHO 0
#define SERVO_REPLY_TIMEOUT_MS 4

// ---- LEDs (WS2815, 12 V, WS2812-style timing) ----
#define LED_DATA_PIN 4
#define LED_COLOR_ORDER GRB
#define MAX_PIXELS_PER_UNIT 3

// ---- Chain ----
#define MAX_UNITS 16
#define FIRST_SERVO_ID 1  // unit i uses servo ID FIRST_SERVO_ID + i

// ---- STS3215 geometry ----
#define STS_STEPS_PER_REV 4096
#define STS_CENTER 2048  // upright position before calibration offset

// ---- Timing ----
#define CONTROL_PERIOD_MS 20  // 50 Hz motion + LED update
// Fastest the firmware will ever move a stick (deg/s). Protects against jumps
// when settings change live and at power-up.
// A 180° cosine-eased swing peaks at ~π/2 × average speed, so 200°/s allows
// swings down to ~1.5 s. STS3215 at 12 V tops out around 270°/s.
#define MAX_SLEW_DEG_PER_S 200.0f

// ---- Wi-Fi ----
#define AP_SSID "BouncingLights"
#define AP_PASSWORD "bouncing123"  // min 8 chars; change before installing
#define MDNS_NAME "bouncinglights"  // http://bouncinglights.local
