#pragma once
// Ersetzt "mdi:name" durch das Icon-Zeichen. Ohne ESPHome-Abhängigkeiten (testbar).
#include <string>
#include "icons.h"

namespace esphome::cat_printer {

inline std::string expand_icons(const std::string &text, std::string *unknown = nullptr) {
  std::string out;
  size_t pos = 0, hit;
  while ((hit = text.find("mdi:", pos)) != std::string::npos) {
    out.append(text, pos, hit - pos);
    size_t end = hit + 4;
    while (end < text.size() && ((text[end] >= 'a' && text[end] <= 'z') || (text[end] >= '0' && text[end] <= '9') ||
                                 text[end] == '-'))
      end++;
    const std::string name = text.substr(hit + 4, end - hit - 4);
    const char *glyph = nullptr;
    for (const Icon &icon : ICONS) {
      if (name == icon.name) {
        glyph = icon.utf8;
        break;
      }
    }
    if (glyph != nullptr) {
      out += glyph;
    } else {
      out.append(text, hit, end - hit);  // unbekannt: als Text stehen lassen
      if (unknown != nullptr)
        *unknown += name + " ";
    }
    pos = end;
  }
  out.append(text, pos, std::string::npos);
  return out;
}

}  // namespace esphome::cat_printer
