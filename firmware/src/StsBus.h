#pragma once
#include <Arduino.h>

// Minimal driver for Feetech STS-series bus servos (STS3215) over half-duplex UART.
// Packet: FF FF ID LEN INSTR PARAMS... CHECKSUM   (LEN = params + 2)
// Multi-byte registers are little-endian on the STS series.
namespace sts {

// Register addresses (STS3215 memory table)
enum Reg : uint8_t {
  ID = 5,
  BAUD = 6,
  MIN_ANGLE = 9,
  MAX_ANGLE = 11,
  TORQUE_ENABLE = 40,
  ACC = 41,
  GOAL_POSITION = 42,
  GOAL_TIME = 44,
  GOAL_SPEED = 46,
  LOCK = 55,
  PRESENT_POSITION = 56,
  PRESENT_SPEED = 58,
  PRESENT_LOAD = 60,
  PRESENT_VOLTAGE = 62,
  PRESENT_TEMPERATURE = 63,
  MOVING = 66,
  PRESENT_CURRENT = 69,
};

enum Instr : uint8_t {
  PING = 0x01,
  READ = 0x02,
  WRITE = 0x03,
  SYNC_WRITE = 0x83,
};

constexpr uint8_t BROADCAST_ID = 0xFE;

struct Feedback {
  uint16_t position = 0;  // 0..4095
  int16_t speed = 0;      // steps/s, signed
  int16_t load = 0;       // 0.1 % of max torque, signed
  float voltage = 0;      // volts
  uint8_t temperature = 0;  // °C
  bool moving = false;
  uint8_t error = 0;  // status byte from the servo (0 = OK)
};

class Bus {
 public:
  void begin(HardwareSerial& serial, int rxPin, int txPin, uint32_t baud);

  bool ping(uint8_t id);
  bool write(uint8_t id, uint8_t addr, const uint8_t* data, uint8_t len);
  bool write8(uint8_t id, uint8_t addr, uint8_t value);
  bool write16(uint8_t id, uint8_t addr, uint16_t value);
  bool read(uint8_t id, uint8_t addr, uint8_t* out, uint8_t len);

  // One packet sets goal position for many servos (no replies).
  void syncWritePositions(const uint8_t* ids, const uint16_t* positions, uint8_t count);

  bool readFeedback(uint8_t id, Feedback& fb);
  bool setTorque(uint8_t id, bool on);
  // Configure speed/acceleration limits (0 = maximum). Motion is shaped in firmware.
  bool setSpeedAcc(uint8_t id, uint16_t speed, uint8_t acc);
  // Change a servo's ID (stored in EEPROM). Connect only that servo to the bus.
  bool changeId(uint8_t oldId, uint8_t newId);

 private:
  void sendPacket(uint8_t id, uint8_t instr, const uint8_t* params, uint8_t paramLen);
  // Returns number of parameter bytes received into out, or -1 on error/timeout.
  int readReply(uint8_t expectedId, uint8_t* out, uint8_t maxLen, uint8_t* errorOut);
  bool readByte(uint8_t& b, uint32_t deadline);

  HardwareSerial* serial_ = nullptr;
};

}  // namespace sts
