#include "cat_console.h"

#ifdef USE_ESP32
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "esphome/core/log.h"

#ifdef USE_LOGGER_UART_SELECTION_USB_SERIAL_JTAG
#include <driver/usb_serial_jtag.h>
#else
#include <driver/uart.h>
#endif

namespace esphome::cat_console {

static const char *const TAG = "console";
static constexpr size_t MAX_LINE = 500;
static constexpr size_t MAX_SEEN = 40;

static int read_serial(uint8_t *buffer, size_t size) {
#ifdef USE_LOGGER_UART_SELECTION_USB_SERIAL_JTAG
  return usb_serial_jtag_read_bytes(buffer, size, 0);
#else
  return uart_read_bytes(UART_NUM_0, buffer, size, 0);
#endif
}

static std::string format_mac(uint64_t a) {
  char out[18];
  snprintf(out, sizeof(out), "%02X:%02X:%02X:%02X:%02X:%02X", (unsigned) (a >> 40) & 0xFF,
           (unsigned) (a >> 32) & 0xFF, (unsigned) (a >> 24) & 0xFF, (unsigned) (a >> 16) & 0xFF,
           (unsigned) (a >> 8) & 0xFF, (unsigned) a & 0xFF);
  return out;
}

static bool parse_mac(const std::string &text, uint64_t &address) {
  unsigned b[6];
  char extra;
  if (sscanf(text.c_str(), "%2x:%2x:%2x:%2x:%2x:%2x%c", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &extra) != 6)
    return false;
  address = 0;
  for (unsigned byte : b)
    address = (address << 8) | byte;
  return true;
}

void CatConsole::setup() {
  this->pref_ = global_preferences->make_preference<uint64_t>(0x43415450UL);
  uint64_t saved = 0;
  if (this->pref_.load(&saved) && saved != 0) {
    this->address_ = saved;
    this->client_->set_address(saved);
    ESP_LOGI(TAG, "Saved printer: %s", format_mac(saved).c_str());
  }
  ESP_LOGI(TAG, "Serial console ready, type 'help'");
}

bool CatConsole::parse_device(const esp32_ble_tracker::ESPBTDevice &device) {
  const std::string name = device.get_name().c_str();
  if (name.empty())
    return false;
  const uint64_t address = device.address_uint64();
  for (auto &seen : this->seen_) {
    if (seen.address == address) {
      seen.rssi = device.get_rssi();
      return false;
    }
  }
  if (this->seen_.size() < MAX_SEEN) {
    this->seen_.push_back({address, name, device.get_rssi()});
    ESP_LOGI(TAG, "BLE device: %s  %s  %d dBm", format_mac(address).c_str(), name.c_str(), device.get_rssi());
  }
  return false;
}

void CatConsole::connect_(uint64_t address) {
  this->address_ = address;
  this->pref_.save(&address);
  global_preferences->sync();
  // erst trennen; loop() verbindet neu, sobald der Client wieder frei ist
  this->client_->set_enabled(false);
  this->reconnect_ = true;
}

void CatConsole::loop() {
  if (this->reconnect_ && this->client_->state() == esp32_ble_tracker::ClientState::IDLE) {
    this->reconnect_ = false;
    this->client_->set_address(this->address_);
    this->client_->set_enabled(true);
    ESP_LOGI(TAG, "Waiting for %s", format_mac(this->address_).c_str());
  }

  uint8_t buffer[64];
  int len = read_serial(buffer, sizeof(buffer));
  for (int i = 0; i < len; i++) {
    char c = static_cast<char>(buffer[i]);
    if (c == '\r' || c == '\n') {
      if (!this->line_.empty()) {
        std::string line;
        line.swap(this->line_);
        this->handle_(line);
      }
    } else if (c == 0x08 || c == 0x7F) {
      // ganzes UTF-8-Zeichen löschen
      while (!this->line_.empty()) {
        bool continuation = (this->line_.back() & 0xC0) == 0x80;
        this->line_.pop_back();
        if (!continuation)
          break;
      }
    } else if (static_cast<uint8_t>(c) >= 0x20 && this->line_.size() < MAX_LINE) {
      this->line_ += c;
    }
  }
}

void CatConsole::handle_(const std::string &line) {
  ESP_LOGI(TAG, "> %s", line.c_str());
  const size_t space = line.find(' ');
  const std::string cmd = line.substr(0, space);
  const std::string arg = space == std::string::npos ? "" : line.substr(space + 1);
  const long number = strtol(arg.c_str(), nullptr, 0);

  if (cmd == "help") {
    ESP_LOGI(TAG, "scan                 list BLE devices seen so far");
    ESP_LOGI(TAG, "mac AA:BB:CC:DD:EE:FF  connect to printer (saved)");
    ESP_LOGI(TAG, "status               connection state");
    ESP_LOGI(TAG, "test                 test print");
    ESP_LOGI(TAG, "text <message>       print text, \\n = new line");
    ESP_LOGI(TAG, "qr <text>            print as QR code (uses 'size')");
    ESP_LOGI(TAG, "size small|medium|large   align left|center|right");
    ESP_LOGI(TAG, "feed <lines>         8 lines = 1 mm");
    ESP_LOGI(TAG, "energy <0-65535>     darkness, e.g. 0x6000");
    ESP_LOGI(TAG, "speed <1-255>        newmodel on|off (GB03)");
  } else if (cmd == "scan") {
    ESP_LOGI(TAG, "%u named devices:", (unsigned) this->seen_.size());
    for (const auto &seen : this->seen_)
      ESP_LOGI(TAG, "  %s  %s  %d dBm", format_mac(seen.address).c_str(), seen.name.c_str(), seen.rssi);
    this->seen_.clear();  // nächster Aufruf zeigt den aktuellen Stand
  } else if (cmd == "mac") {
    uint64_t address;
    if (parse_mac(arg, address)) {
      this->connect_(address);
    } else {
      ESP_LOGW(TAG, "Usage: mac AA:BB:CC:DD:EE:FF");
    }
  } else if (cmd == "status") {
    ESP_LOGI(TAG, "printer %s, ready: %s, busy: %s, free heap: %u",
             this->address_ ? format_mac(this->address_).c_str() : "(not set)",
             YESNO(this->printer_->is_ready()), YESNO(this->printer_->is_busy()),
             (unsigned) esp_get_free_heap_size());
  } else if (cmd == "test") {
    this->printer_->print_text("Hallo!\nÄÖÜ äöü ß 12,50 €", this->font_, "center");
  } else if (cmd == "text" && !arg.empty()) {
    std::string text = arg;
    for (size_t pos; (pos = text.find("\\n")) != std::string::npos;)
      text.replace(pos, 2, "\n");
    this->printer_->print_text(text, this->font_, this->align_);
  } else if (cmd == "qr" && !arg.empty()) {
    this->printer_->print_qr(arg, this->font_ == this->small_ ? "small" : this->font_ == this->large_ ? "large" : "medium");
  } else if (cmd == "size" && (arg == "small" || arg == "medium" || arg == "large")) {
    this->font_ = arg == "small" ? this->small_ : arg == "large" ? this->large_ : this->medium_;
  } else if (cmd == "align" && (arg == "left" || arg == "center" || arg == "right")) {
    this->align_ = arg;
  } else if (cmd == "feed") {
    this->printer_->feed(number > 0 ? number : 80);
  } else if (cmd == "energy" && number > 0 && number <= 0xFFFF) {
    this->printer_->set_energy(number);
  } else if (cmd == "speed" && number > 0 && number <= 255) {
    this->printer_->set_speed(number);
  } else if (cmd == "newmodel" && (arg == "on" || arg == "off")) {
    this->printer_->set_new_model(arg == "on");
  } else {
    ESP_LOGW(TAG, "Unknown command or argument, type 'help'");
  }
}

}  // namespace esphome::cat_console
#endif
