#pragma once
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/cat_printer/cat_printer.h"

#ifdef USE_ESP32
#include <string>
#include <vector>

namespace esphome::cat_console {

// Befehlszeile auf der Log-Schnittstelle zum Testen ohne WLAN/Home Assistant.
class CatConsole : public Component, public esp32_ble_tracker::ESPBTDeviceListener {
 public:
  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::LATE; }
  bool parse_device(const esp32_ble_tracker::ESPBTDevice &device) override;

  void set_printer(cat_printer::CatPrinter *printer) { this->printer_ = printer; }
  void set_client(ble_client::BLEClient *client) { this->client_ = client; }
  void set_fonts(font::Font *small, font::Font *medium, font::Font *large) {
    this->small_ = small;
    this->medium_ = medium;
    this->large_ = large;
    this->font_ = medium;
  }

 protected:
  struct Seen {
    uint64_t address;
    std::string name;
    int rssi;
  };

  void handle_(const std::string &line);
  void connect_(uint64_t address);

  cat_printer::CatPrinter *printer_{nullptr};
  ble_client::BLEClient *client_{nullptr};
  font::Font *small_{nullptr}, *medium_{nullptr}, *large_{nullptr}, *font_{nullptr};
  std::string align_{"left"};
  std::string line_;
  std::vector<Seen> seen_;
  ESPPreferenceObject pref_;
  uint64_t address_{0};
  bool reconnect_{false};
};

}  // namespace esphome::cat_console
#endif
