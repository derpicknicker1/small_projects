# Cat Printer via ESPHome (ESP32-C3)

*Deutsche Version: [README.md](README.md)*

Connects a cheap Bluetooth thermal printer ("cat printer", 58 mm, 384 pixels per line) to Home Assistant using an ESP32-C3. Print via actions from automations, or test over the serial port. Note: the names of entities, buttons and serial test print are in German.

## Status

- Text printing has been tried on real hardware (ESP32-C3 SuperMini).
- QR codes and icons compile and are partly covered by PC tests, but are **not yet confirmed on paper**.
- Image printing (`print_image`) is not implemented yet.

## Features

- Text in three sizes, left, centred or right, with word wrap and umlauts
- Material Design Icons inside text: `mdi:trash-can Trash`
- QR codes
- Paper feed
- Sensors "Drucker verbunden" (printer connected) and "Druckt" (printing), button "Testdruck" (test print)
- Serial console: find and test the printer without WiFi or Home Assistant

## Hardware

- ESP32-C3 (SuperMini or DevKit)
- Cat printer with BLE service `AE30` or `AF30` (GB01/GB02/GB03/GT01/YT01/MX05–MX10 family)
- Power supply for the printer, otherwise it switches itself off

## Flashing

| File in `firmware/` | Use |
| --- | --- |
| `catprinter-c3-usb.factory.bin` | USB wired directly to the C3 (SuperMini, XIAO). Port shows as "USB JTAG/serial" |
| `catprinter-c3-uart.factory.bin` | Boards with a CP210x or CH340 bridge |
| `*.ota.bin` | Update over WiFi once flashed |

1. Open <https://web.esphome.io> in Chrome or Edge, **Connect**, then **Install** and pick the `factory.bin`.
2. If connecting fails: hold BOOT, tap RESET, release BOOT.

The binaries contain **no credentials**. Built with ESPHome 2026.12.3.

## Setup

**WiFi:** Join the hotspot `CatPrinter Setup` (password `catprinter`) and enter your WiFi in the portal.

> The prebuilt binaries have **no OTA password**, and the hotspot password is public. Anyone on the same network can upload firmware. For permanent use, build it yourself and set `password`.

**Pair the printer:** Open a serial terminal at 115200 baud (PuTTY or <https://googlechromelabs.github.io/serial-terminal/>), switch the printer on, close the printer's phone app.

```
scan                      lists Bluetooth devices with MAC
mac AA:BB:CC:DD:EE:FF     connect printer (saved)
test                      test print
```

**Home Assistant:** Add the discovered ESPHome device. Home Assistant provisions the API key itself.

## Printing from Home Assistant

```yaml
action: esphome.catprinter_print_text
data:
  message: "mdi:cart Shopping\n- Milk\n- Bread"
  size: medium      # small | medium | large
  align: left       # left | center | right
```

```yaml
action: esphome.catprinter_print_qr
data:
  message: "WIFI:T:WPA;S:NetworkName;P:Password;;"
  size: medium      # small | medium | large
```

`esphome.catprinter_feed` with `lines: 80` advances the paper by about 1 cm.

A new job is dropped while printing. A queued script (adjust entity names if needed):

```yaml
alias: Print
mode: queued
fields:
  message:
    selector:
      text:
        multiline: true
sequence:
  - wait_template: "{{ is_state('binary_sensor.cat_printer_druckt', 'off') }}"
    timeout: "00:01:00"
    continue_on_timeout: false
  - action: esphome.catprinter_print_text
    data:
      message: "{{ message }}"
      size: medium
      align: left
  - delay: 1
```

## Serial commands

| Command | Effect |
| --- | --- |
| `help` | overview |
| `scan` | BLE devices seen |
| `mac <MAC>` | connect printer and save |
| `status` | connection and free memory |
| `test` | test print |
| `text <text>` | print text, `\n` = new line |
| `qr <text>` | print QR code |
| `size small\|medium\|large` | font size |
| `align left\|center\|right` | alignment |
| `feed <lines>` | feed, 8 lines = 1 mm |
| `energy <1–65535>` | darkness, e.g. `0x6000` |
| `speed <1–255>` | the printer's speed command |
| `newmodel on\|off` | extra start byte for the GB03 |

`energy`, `speed` and `newmodel` last until reboot. To make them permanent set `energy`, `speed`, `new_model` under `cat_printer:` in `config/catprinter.yaml`.

## Icons

The selection is in [`tools/icons.txt`](tools/icons.txt). After changes, regenerate the tables and rebuild:

```bash
curl -LO https://raw.githubusercontent.com/Templarian/MaterialDesign-Webfont/v7.4.47/scss/_variables.scss
python3 -I tools/gen_icons.py _variables.scss
```

## Building

In the project folder:

```bash
docker run --rm -v "$PWD/config":/config ghcr.io/esphome/esphome:2026.12.3 compile catprinter.yaml
# UART variant:
docker run --rm -v "$PWD/config":/config ghcr.io/esphome/esphome:2026.12.3 -s serial UART0 compile catprinter.yaml
```

Protocol and icon tests on a PC:

```bash
g++ -std=c++17 -I config/components/cat_printer tests/test_protocol.cpp -o /tmp/t && /tmp/t
g++ -std=c++17 -I config/components/cat_printer tests/test_icons.cpp -o /tmp/t && /tmp/t
```

## Layout

| Path | Content |
| --- | --- |
| `config/catprinter.yaml` | ESPHome configuration |
| `config/components/cat_printer` | protocol, text/icon/QR rendering, BLE transfer |
| `config/components/cat_console` | serial commands |
| `tools/` | icon list and generator |
| `tests/` | tests without hardware |
| `firmware/` | prebuilt binaries |

## Protocol

BLE service `AE30`, write to `AE01`, notifications on `AE02`. Packet: `51 78 <cmd> 00 <length, 2 bytes> <data> <CRC8> FF`. One image row is 48 bytes, bit 0 is the leftmost pixel. Feed is sent as blank rows so it also works on MX models.

## Troubleshooting

- **Long lines print fainter:** Probably not enough current when many dots heat at once. Charge the battery, use a strong supply, use a smaller or non-bold font.
- **`speed` has no effect:** The reference projects interpret the command differently; not every model reacts.
- **WiFi fails (SuperMini):** enable `output_power: 8.5dB` in the YAML.

## Credits

The protocol comes from these reverse engineering projects:

- [NaitLee/Cat-Printer](https://github.com/NaitLee/Cat-Printer)
- [rbaron/catprinter](https://github.com/rbaron/catprinter)

Also uses [ESPHome](https://esphome.io), [qr-code-generator-library](https://github.com/wjtje/qr-code-generator-library), [Roboto Mono](https://fonts.google.com/specimen/Roboto+Mono) and [Material Design Icons](https://github.com/Templarian/MaterialDesign).
