#include "cat_printer.h"
#include "expand.h"

#ifdef USE_ESP32
#include <algorithm>
#include <memory>
#include <qrcodegen.h>
#include "esphome/components/display/display.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::cat_printer {

static const char *const TAG = "cat_printer";

namespace espbt = esphome::esp32_ble_tracker;

static constexpr uint16_t SERVICE_UUIDS[] = {0xAE30, 0xAF30};
static constexpr uint16_t WRITE_UUID = 0xAE01;
static constexpr uint16_t NOTIFY_UUID = 0xAE02;
static constexpr uint32_t WRITE_INTERVAL_MS = 20;
static constexpr uint32_t PAUSE_TIMEOUT_MS = 30000;
static constexpr size_t MAX_CHUNK = 200;

// Monochrome Zeichenfläche für eine Textzeile; nutzt das Font-Rendering von ESPHome.
class Canvas : public display::Display {
 public:
  Canvas(uint8_t *data, int height) : data_(data), height_(height) {}
  void update() override {}
  display::DisplayType get_display_type() override { return display::DisplayType::DISPLAY_TYPE_BINARY; }
  void draw_pixel_at(int x, int y, Color color) override {
    if (x < 0 || y < 0 || x >= PRINT_WIDTH || y >= this->height_ || !color.is_on())
      return;
    this->data_[y * ROW_BYTES + x / 8] |= 1 << (x % 8);  // Bit 0 = linkes Pixel
  }

 protected:
  int get_width_internal() override { return PRINT_WIDTH; }
  int get_height_internal() override { return this->height_; }
  uint8_t *data_;
  int height_;
};

static int text_width(font::Font *font, const std::string &text) {
  int width, x_offset, baseline, height;
  font->measure(text.c_str(), &width, &x_offset, &baseline, &height);
  return width;
}

static size_t utf8_len(uint8_t lead) { return lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4; }

// Umbruch an Leerzeichen; zu lange Wörter werden hart (UTF-8-sicher) getrennt.
static std::vector<std::string> wrap(font::Font *font, const std::string &text, size_t max_lines) {
  std::vector<std::string> lines;
  std::string line;
  size_t i = 0;
  while (i < text.size() && lines.size() < max_lines) {
    if (text[i] == '\n') {
      lines.push_back(line);
      line.clear();
      i++;
      continue;
    }
    size_t len = std::min(utf8_len(text[i]), text.size() - i);
    std::string next = line + text.substr(i, len);
    if (text[i] != '\r' && text_width(font, next) > PRINT_WIDTH && !line.empty()) {
      size_t space = line.rfind(' ');
      if (text[i] == ' ') {
        lines.push_back(line);
        line.clear();
        i++;
      } else if (space != std::string::npos) {
        lines.push_back(line.substr(0, space));
        line.erase(0, space + 1);
      } else {
        lines.push_back(line);
        line.clear();
      }
      App.feed_wdt();
      continue;
    }
    if (text[i] != '\r')
      line = next;
    i += len;
  }
  if (!line.empty() && lines.size() < max_lines)
    lines.push_back(line);
  return lines;
}

void CatPrinter::dump_config() {
  ESP_LOGCONFIG(TAG, "Cat Printer:\n  Energy: 0x%04X\n  Speed: %u\n  Feed: %u rows\n  Max rows: %u", this->energy_,
                this->speed_, this->feed_rows_, this->max_rows_);
}

bool CatPrinter::can_start_() {
  if (!this->is_ready()) {
    ESP_LOGW(TAG, "Printer not connected, job dropped");
    return false;
  }
  if (this->is_busy()) {
    ESP_LOGW(TAG, "Printer busy, job dropped");
    return false;
  }
  return true;
}

bool CatPrinter::print_text(const std::string &text, font::Font *font, const std::string &align) {
  if (!this->can_start_())
    return false;
  const int height = font->get_height();
  const size_t max_lines = this->max_rows_ / height;
  std::string unknown;
  auto lines = wrap(font, expand_icons(text, &unknown), max_lines);
  if (!unknown.empty())
    ESP_LOGW(TAG, "Unknown icons: %s", unknown.c_str());
  if (lines.empty())
    return false;
  this->bitmap_.assign(lines.size() * height * ROW_BYTES, 0);
  for (size_t n = 0; n < lines.size(); n++) {
    Canvas canvas(&this->bitmap_[n * height * ROW_BYTES], height);
    int free_px = std::max(0, PRINT_WIDTH - text_width(font, lines[n]));
    int x = align == "center" ? free_px / 2 : align == "right" ? free_px : 0;
    font->print(x, 0, &canvas, display::COLOR_ON, lines[n].c_str(), display::COLOR_OFF);
    App.feed_wdt();
  }
  this->start_job_(this->feed_rows_);
  return true;
}

bool CatPrinter::print_qr(const std::string &text, const std::string &size) {
  if (!this->can_start_() || text.empty())
    return false;
  // Version 25 = 117 Module, damit ein Modul mindestens 3 Pixel groß bleibt
  static constexpr int MAX_VERSION = 25;
  static constexpr int QUIET = 4;  // Ruhezone in Modulen
  auto qr = std::make_unique<uint8_t[]>(qrcodegen_BUFFER_LEN_FOR_VERSION(MAX_VERSION));
  auto temp = std::make_unique<uint8_t[]>(qrcodegen_BUFFER_LEN_FOR_VERSION(MAX_VERSION));
  if (!qrcodegen_encodeText(text.c_str(), temp.get(), qr.get(), qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
                            MAX_VERSION, qrcodegen_Mask_AUTO, true)) {
    ESP_LOGW(TAG, "Text too long for QR code (%u bytes)", static_cast<unsigned>(text.size()));
    return false;
  }
  const int modules = qrcodegen_getSize(qr.get());
  const int total = modules + 2 * QUIET;
  const int wanted = size == "small" ? 4 : size == "large" ? PRINT_WIDTH : 7;
  const int scale = std::min({wanted, PRINT_WIDTH / total, static_cast<int>(this->max_rows_) / total});
  if (scale < 1) {
    ESP_LOGW(TAG, "QR code does not fit, increase max_rows");
    return false;
  }
  const int height = total * scale;
  const int left = (PRINT_WIDTH - modules * scale) / 2;
  this->bitmap_.assign(height * ROW_BYTES, 0);
  Canvas canvas(this->bitmap_.data(), height);
  for (int y = 0; y < modules * scale; y++) {
    for (int x = 0; x < modules * scale; x++) {
      if (qrcodegen_getModule(qr.get(), x / scale, y / scale))
        canvas.draw_pixel_at(left + x, QUIET * scale + y, display::COLOR_ON);
    }
  }
  ESP_LOGD(TAG, "QR code: %d modules, %d px per module", modules, scale);
  this->start_job_(this->feed_rows_);
  return true;
}

bool CatPrinter::feed(int rows) {
  if (!this->can_start_())
    return false;
  this->bitmap_.clear();
  this->start_job_(std::clamp(rows, 1, static_cast<int>(this->max_rows_)));
  return true;
}

void CatPrinter::start_job_(int feed_rows) {
  this->tx_.clear();
  this->next_row_ = 0;
  this->feed_left_ = feed_rows;
  this->paused_ = false;
  this->phase_ = Phase::PROLOGUE;
  ESP_LOGD(TAG, "Job started: %u rows", static_cast<unsigned>(this->bitmap_.size() / ROW_BYTES));
}

// Füllt den Sendepuffer mit dem nächsten Teil des Jobs.
bool CatPrinter::refill_() {
  static const uint8_t BLANK[ROW_BYTES] = {};
  switch (this->phase_) {
    case Phase::PROLOGUE:
      append_prologue(this->tx_, this->energy_, this->speed_, this->new_model_);
      this->phase_ = Phase::ROWS;
      return true;
    case Phase::ROWS:
      if (this->next_row_ * ROW_BYTES < this->bitmap_.size()) {
        append_frame(this->tx_, CMD_FEED_ROW_BITMAP, &this->bitmap_[this->next_row_++ * ROW_BYTES], ROW_BYTES);
      } else {
        this->phase_ = Phase::EPILOGUE;
      }
      return true;
    case Phase::EPILOGUE:
      append_lattice_end(this->tx_);
      this->phase_ = Phase::FEED;
      return true;
    case Phase::FEED:
      // Leerzeilen statt Vorschubbefehl: funktioniert auch bei MX-Modellen
      if (this->feed_left_ > 0) {
        this->feed_left_--;
        append_frame(this->tx_, CMD_FEED_ROW_BITMAP, BLANK, ROW_BYTES);
      } else {
        append_frame(this->tx_, CMD_STATE, {0x00});
        this->phase_ = Phase::DONE;
      }
      return true;
    default:
      return false;
  }
}

void CatPrinter::abort_() {
  this->phase_ = Phase::IDLE;
  this->paused_ = false;
  std::vector<uint8_t>().swap(this->bitmap_);
  std::vector<uint8_t>().swap(this->tx_);
}

void CatPrinter::loop() {
  if (this->phase_ == Phase::IDLE)
    return;
  const uint32_t now = millis();
  if (this->paused_) {
    if (now - this->paused_since_ > PAUSE_TIMEOUT_MS) {
      ESP_LOGW(TAG, "Printer paused too long (paper empty?), job aborted");
      this->abort_();
    }
    return;
  }
  if (now - this->last_write_ < WRITE_INTERVAL_MS)
    return;

  const size_t chunk = std::min<size_t>(this->mtu_ - 3, MAX_CHUNK);
  while (this->tx_.size() < chunk && this->refill_()) {
  }
  if (this->tx_.empty()) {
    ESP_LOGD(TAG, "Job sent");
    this->abort_();
    return;
  }
  const size_t len = std::min(chunk, this->tx_.size());
  esp_err_t err = esp_ble_gattc_write_char(this->parent()->get_gattc_if(), this->parent()->get_conn_id(),
                                           this->write_handle_, len, this->tx_.data(), ESP_GATT_WRITE_TYPE_NO_RSP,
                                           ESP_GATT_AUTH_REQ_NONE);
  this->last_write_ = now;
  if (err != ESP_OK) {
    ESP_LOGV(TAG, "Write failed (%s), retrying", esp_err_to_name(err));
    return;
  }
  this->tx_.erase(this->tx_.begin(), this->tx_.begin() + len);
}

void CatPrinter::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                     esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_CFG_MTU_EVT:
      if (param->cfg_mtu.status == ESP_GATT_OK)
        this->mtu_ = param->cfg_mtu.mtu;
      break;
    case ESP_GATTC_SEARCH_CMPL_EVT: {
      for (uint16_t service : SERVICE_UUIDS) {
        auto *write = this->parent()->get_characteristic(service, WRITE_UUID);
        auto *notify = this->parent()->get_characteristic(service, NOTIFY_UUID);
        if (write == nullptr || notify == nullptr)
          continue;
        ESP_LOGD(TAG, "Service 0x%04X found", service);
        this->write_handle_ = write->handle;
        this->notify_handle_ = notify->handle;
        this->parent()->register_for_notify(this->notify_handle_);
        return;
      }
      ESP_LOGE(TAG, "No cat printer service (AE30/AF30) on this device");
      break;
    }
    case ESP_GATTC_REG_FOR_NOTIFY_EVT:
      if (param->reg_for_notify.handle == this->notify_handle_) {
        this->node_state = espbt::ClientState::ESTABLISHED;
        ESP_LOGI(TAG, "Printer ready (MTU %u)", this->mtu_);
      }
      break;
    case ESP_GATTC_NOTIFY_EVT: {
      if (param->notify.handle != this->notify_handle_)
        break;
      const uint8_t *data = param->notify.value;
      char hex[format_hex_pretty_size(20)];
      ESP_LOGD(TAG, "Notify: %s",
               format_hex_pretty_to(hex, data, std::min<uint16_t>(param->notify.value_len, 20)));
      if (param->notify.value_len >= 7 && data[0] == 0x51 && data[1] == 0x78 && data[2] == CMD_FLOW) {
        this->paused_ = data[6] != 0x00;  // 0x10 = Puffer voll, 0x00 = weiter
        if (this->paused_)
          this->paused_since_ = millis();
      }
      break;
    }
    case ESP_GATTC_DISCONNECT_EVT:
    case ESP_GATTC_CLOSE_EVT:
      if (this->is_busy())
        ESP_LOGW(TAG, "Disconnected during job");
      this->write_handle_ = 0;
      this->notify_handle_ = 0;
      this->mtu_ = 23;
      this->abort_();
      break;
    default:
      break;
  }
}

}  // namespace esphome::cat_printer
#endif
