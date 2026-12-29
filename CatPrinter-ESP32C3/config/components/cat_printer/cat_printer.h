#pragma once
#include "esphome/core/component.h"
#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/font/font.h"
#include "protocol.h"

#ifdef USE_ESP32
#include <string>
#include <vector>

namespace esphome::cat_printer {

class CatPrinter : public Component, public ble_client::BLEClientNode {
 public:
  void loop() override;
  void dump_config() override;
  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;

  void set_energy(uint16_t energy) { this->energy_ = energy; }
  void set_speed(uint8_t speed) { this->speed_ = speed; }
  void set_new_model(bool new_model) { this->new_model_ = new_model; }
  void set_feed(uint16_t rows) { this->feed_rows_ = rows; }
  void set_max_rows(uint16_t rows) { this->max_rows_ = rows; }

  /// align: "left", "center", "right"
  bool print_text(const std::string &text, font::Font *font, const std::string &align);
  /// size: "small", "medium", "large" (größtmöglich)
  bool print_qr(const std::string &text, const std::string &size);
  /// Papiervorschub in Pixelzeilen (8 Zeilen = 1 mm)
  bool feed(int rows);

  bool is_ready() const { return this->write_handle_ != 0 && this->node_state == esp32_ble_tracker::ClientState::ESTABLISHED; }
  bool is_busy() const { return this->phase_ != Phase::IDLE; }

 protected:
  enum class Phase : uint8_t { IDLE, PROLOGUE, ROWS, EPILOGUE, FEED, DONE };

  bool can_start_();
  void start_job_(int feed_rows);
  bool refill_();
  void abort_();

  uint16_t energy_{0x4000};
  uint8_t speed_{32};
  bool new_model_{false};
  uint16_t feed_rows_{80};
  uint16_t max_rows_{800};

  uint16_t write_handle_{0};
  uint16_t notify_handle_{0};
  uint16_t mtu_{23};
  bool paused_{false};
  uint32_t paused_since_{0};
  uint32_t last_write_{0};

  std::vector<uint8_t> bitmap_;  // ROW_BYTES pro Zeile
  std::vector<uint8_t> tx_;      // noch nicht gesendete Bytes
  Phase phase_{Phase::IDLE};
  size_t next_row_{0};
  int feed_left_{0};
};

}  // namespace esphome::cat_printer
#endif
