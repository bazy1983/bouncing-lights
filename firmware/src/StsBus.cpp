#include "StsBus.h"

#include "config.h"

namespace sts {

void Bus::begin(HardwareSerial& serial, int rxPin, int txPin, uint32_t baud) {
  serial_ = &serial;
  serial_->begin(baud, SERIAL_8N1, rxPin, txPin);
  serial_->setTimeout(SERVO_REPLY_TIMEOUT_MS);
}

void Bus::sendPacket(uint8_t id, uint8_t instr, const uint8_t* params, uint8_t paramLen) {
  uint8_t len = paramLen + 2;
  uint8_t sum = id + len + instr;
  uint8_t header[5] = {0xFF, 0xFF, id, len, instr};

  while (serial_->available()) serial_->read();  // drop stale bytes

  serial_->write(header, sizeof(header));
  for (uint8_t i = 0; i < paramLen; i++) sum += params[i];
  if (paramLen) serial_->write(params, paramLen);
  serial_->write((uint8_t)~sum);
  serial_->flush();  // wait until transmitted (bus turnaround)

#if SERVO_BUS_ECHO
  // Discard our own bytes echoed back on RX.
  uint32_t deadline = millis() + SERVO_REPLY_TIMEOUT_MS;
  uint8_t b;
  for (uint16_t i = 0; i < 6u + paramLen; i++) {
    if (!readByte(b, deadline)) break;
  }
#endif
}

bool Bus::readByte(uint8_t& b, uint32_t deadline) {
  while (!serial_->available()) {
    if ((int32_t)(millis() - deadline) > 0) return false;
  }
  b = serial_->read();
  return true;
}

int Bus::readReply(uint8_t expectedId, uint8_t* out, uint8_t maxLen, uint8_t* errorOut) {
  uint32_t deadline = millis() + SERVO_REPLY_TIMEOUT_MS;
  uint8_t b, prev = 0;

  // Find the FF FF header.
  while (true) {
    if (!readByte(b, deadline)) return -1;
    if (prev == 0xFF && b == 0xFF) break;
    prev = b;
  }
  uint8_t id, len, err;
  if (!readByte(id, deadline)) return -1;
  if (id == 0xFF && !readByte(id, deadline)) return -1;  // tolerate a third FF
  if (!readByte(len, deadline) || !readByte(err, deadline)) return -1;
  if (len < 2) return -1;

  uint8_t paramLen = len - 2;
  uint8_t sum = id + len + err;
  for (uint8_t i = 0; i < paramLen; i++) {
    if (!readByte(b, deadline)) return -1;
    sum += b;
    if (i < maxLen) out[i] = b;
  }
  uint8_t chk;
  if (!readByte(chk, deadline)) return -1;
  if ((uint8_t)~sum != chk || id != expectedId) return -1;
  if (errorOut) *errorOut = err;
  return paramLen > maxLen ? maxLen : paramLen;
}

bool Bus::ping(uint8_t id) {
  sendPacket(id, PING, nullptr, 0);
  return readReply(id, nullptr, 0, nullptr) >= 0;
}

bool Bus::write(uint8_t id, uint8_t addr, const uint8_t* data, uint8_t len) {
  uint8_t params[16];
  if (len > sizeof(params) - 1) return false;
  params[0] = addr;
  memcpy(params + 1, data, len);
  sendPacket(id, WRITE, params, len + 1);
  if (id == BROADCAST_ID) return true;  // no reply to broadcast
  return readReply(id, nullptr, 0, nullptr) >= 0;
}

bool Bus::write8(uint8_t id, uint8_t addr, uint8_t value) { return write(id, addr, &value, 1); }

bool Bus::write16(uint8_t id, uint8_t addr, uint16_t value) {
  uint8_t d[2] = {(uint8_t)(value & 0xFF), (uint8_t)(value >> 8)};
  return write(id, addr, d, 2);
}

bool Bus::read(uint8_t id, uint8_t addr, uint8_t* out, uint8_t len) {
  uint8_t params[2] = {addr, len};
  sendPacket(id, READ, params, 2);
  return readReply(id, out, len, nullptr) == len;
}

void Bus::syncWritePositions(const uint8_t* ids, const uint16_t* positions, uint8_t count) {
  if (count == 0) return;
  // params: startAddr, dataLen, then [id, posL, posH] per servo
  uint8_t params[2 + MAX_UNITS * 3];
  if (count > MAX_UNITS) count = MAX_UNITS;
  params[0] = GOAL_POSITION;
  params[1] = 2;
  uint8_t n = 2;
  for (uint8_t i = 0; i < count; i++) {
    params[n++] = ids[i];
    params[n++] = positions[i] & 0xFF;
    params[n++] = positions[i] >> 8;
  }
  sendPacket(BROADCAST_ID, SYNC_WRITE, params, n);
}

static int16_t signMagnitude(uint16_t raw, uint8_t signBit) {
  int16_t v = raw & ((1u << signBit) - 1);
  return (raw & (1u << signBit)) ? -v : v;
}

bool Bus::readFeedback(uint8_t id, Feedback& fb) {
  // Registers 56..66 in one read: pos(2) speed(2) load(2) volt(1) temp(1) ... moving(66)
  const uint8_t len = MOVING - PRESENT_POSITION + 1;
  uint8_t d[len];
  uint8_t params[2] = {PRESENT_POSITION, len};
  sendPacket(id, READ, params, 2);
  uint8_t err = 0;
  if (readReply(id, d, len, &err) != len) return false;
  fb.position = (d[0] | (d[1] << 8)) & 0x0FFF;
  fb.speed = signMagnitude(d[2] | (d[3] << 8), 15);
  fb.load = signMagnitude(d[4] | (d[5] << 8), 10);
  fb.voltage = d[6] / 10.0f;
  fb.temperature = d[7];
  fb.moving = d[MOVING - PRESENT_POSITION] != 0;
  fb.error = err;
  return true;
}

bool Bus::setTorque(uint8_t id, bool on) { return write8(id, TORQUE_ENABLE, on ? 1 : 0); }

bool Bus::setSpeedAcc(uint8_t id, uint16_t speed, uint8_t acc) {
  return write8(id, ACC, acc) && write16(id, GOAL_SPEED, speed);
}

bool Bus::changeId(uint8_t oldId, uint8_t newId) {
  if (!write8(oldId, LOCK, 0)) return false;  // unlock EEPROM
  if (!write8(oldId, ID, newId)) return false;
  delay(10);
  return write8(newId, LOCK, 1);  // lock again under the new ID
}

}  // namespace sts
