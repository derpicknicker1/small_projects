// g++ -std=c++17 -I config/components/cat_printer tests/test_protocol.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cstdio>
#include "protocol.h"
using namespace esphome::cat_printer;

static std::vector<uint8_t> frame(uint8_t cmd, std::initializer_list<uint8_t> payload) {
  std::vector<uint8_t> out;
  append_frame(out, cmd, payload);
  return out;
}

int main() {
  // Referenzbytes aus den Quellprojekten
  using V = std::vector<uint8_t>;
  assert(frame(CMD_QUALITY, {0x32}) == (V{0x51, 0x78, 0xA4, 0, 1, 0, 0x32, 0x9E, 0xFF}));
  assert(frame(0xBD, {0x19}) == (V{0x51, 0x78, 0xBD, 0, 1, 0, 0x19, 0x4F, 0xFF}));
  assert(frame(0xA1, {0x30, 0x00}) == (V{0x51, 0x78, 0xA1, 0, 2, 0, 0x30, 0, 0xF9, 0xFF}));
  assert(frame(CMD_APPLY, {0x01}) == (V{0x51, 0x78, 0xBE, 0, 1, 0, 1, 7, 0xFF}));
  std::vector<uint8_t> job;
  append_prologue(job, 0x4000, 32, false);
  assert(job[job.size() - 2] == 0xA1 && job.back() == 0xFF);  // CRC Lattice-Start
  job.clear();
  append_lattice_end(job);
  assert(job[17] == 0x11 && job[18] == 0xFF);  // CRC Lattice-Ende
  puts("OK");
}
