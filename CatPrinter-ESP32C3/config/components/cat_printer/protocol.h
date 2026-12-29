#pragma once
// Cat-Printer-Protokoll (nach NaitLee/Cat-Printer und rbaron/catprinter).
// Ohne ESPHome-Abhängigkeiten, damit es auf dem PC testbar ist (tests/).
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace esphome::cat_printer {

static constexpr int PRINT_WIDTH = 384;
static constexpr size_t ROW_BYTES = PRINT_WIDTH / 8;

enum Command : uint8_t {
  CMD_FEED_ROW_BITMAP = 0xA2,
  CMD_STATE = 0xA3,
  CMD_QUALITY = 0xA4,
  CMD_LATTICE = 0xA6,
  CMD_UPDATE = 0xA9,
  CMD_FLOW = 0xAE,
  CMD_ENERGY = 0xAF,
  CMD_SPEED = 0xBD,
  CMD_APPLY = 0xBE,
};

inline uint8_t crc8(const uint8_t *data, size_t len) {
  uint8_t crc = 0;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++)
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07) : static_cast<uint8_t>(crc << 1);
  }
  return crc;
}

// 51 78 <cmd> 00 <len lo> <len hi> <payload> <crc8 über payload> FF
inline void append_frame(std::vector<uint8_t> &out, uint8_t cmd, const uint8_t *payload, size_t len) {
  out.insert(out.end(), {0x51, 0x78, cmd, 0x00, static_cast<uint8_t>(len & 0xFF), static_cast<uint8_t>(len >> 8)});
  out.insert(out.end(), payload, payload + len);
  out.push_back(crc8(payload, len));
  out.push_back(0xFF);
}

inline void append_frame(std::vector<uint8_t> &out, uint8_t cmd, std::initializer_list<uint8_t> payload) {
  append_frame(out, cmd, payload.begin(), payload.size());
}

inline void append_prologue(std::vector<uint8_t> &out, uint16_t energy, uint8_t speed, bool new_model) {
  append_frame(out, CMD_STATE, {0x00});
  if (new_model)
    out.push_back(0x12);
  append_frame(out, CMD_STATE, {0x00});
  append_frame(out, CMD_QUALITY, {0x32});  // 200 dpi
  append_frame(out, CMD_SPEED, {speed});
  append_frame(out, CMD_ENERGY, {static_cast<uint8_t>(energy & 0xFF), static_cast<uint8_t>(energy >> 8)});
  append_frame(out, CMD_APPLY, {0x01});
  append_frame(out, CMD_UPDATE, {0x00});
  append_frame(out, CMD_LATTICE, {0xAA, 0x55, 0x17, 0x38, 0x44, 0x5F, 0x5F, 0x5F, 0x44, 0x38, 0x2C});
}

inline void append_lattice_end(std::vector<uint8_t> &out) {
  append_frame(out, CMD_LATTICE, {0xAA, 0x55, 0x17, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x17});
  append_frame(out, CMD_SPEED, {0x08});
}

}  // namespace esphome::cat_printer
