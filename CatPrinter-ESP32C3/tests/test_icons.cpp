#include <cassert>
#include <cstdio>
#include "expand.h"
using namespace esphome::cat_printer;

int main() {
  std::string unknown;
  assert(expand_icons("ohne Icon") == "ohne Icon");
  assert(expand_icons("mdi:trash-can Müll").find("mdi:") == std::string::npos);
  assert(expand_icons("a mdi:gibtsnicht b", &unknown) == "a mdi:gibtsnicht b" && unknown == "gibtsnicht ");
  assert(expand_icons("mdi:home!").back() == '!');
  puts("OK");
}
