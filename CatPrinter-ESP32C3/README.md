# Cat Printer über ESPHome (ESP32-C3)

*English version: [README.en.md](README.en.md)*

Bindet einen günstigen Bluetooth-Bondrucker („Cat Printer“, 58 mm, 384 Pixel pro Zeile) mit einem ESP32-C3 in Home Assistant ein. Gedruckt wird per Aktion aus Automationen oder zum Testen über die serielle Schnittstelle.

## Stand

- Textdruck ist an echter Hardware ausprobiert (ESP32-C3 SuperMini).
- QR-Code und Icons bauen und sind teilweise per PC-Test geprüft, **auf Papier noch nicht bestätigt**.
- Bilddruck (`print_image`) fehlt noch.

## Funktionen

- Text in drei Größen, links, zentriert oder rechts, mit Zeilenumbruch und Umlauten
- Material-Design-Icons im Text: `mdi:trash-can Müll`
- QR-Codes
- Papiervorschub
- Sensoren „Drucker verbunden“ und „Druckt“, Taste „Testdruck“
- Serielle Konsole: Drucker suchen und testen ohne WLAN und Home Assistant

## Hardware

- ESP32-C3 (SuperMini oder DevKit)
- Cat Printer mit BLE-Dienst `AE30` oder `AF30` (Familie GB01/GB02/GB03/GT01/YT01/MX05–MX10)
- Stromversorgung für den Drucker, sonst schaltet er sich ab

## Firmware flashen

| Datei in `firmware/` | Wofür |
| --- | --- |
| `catprinter-c3-usb.factory.bin` | USB direkt am C3 (SuperMini, XIAO). Port heißt „USB JTAG/serial“ |
| `catprinter-c3-uart.factory.bin` | Board mit Wandlerchip CP210x oder CH340 |
| `*.ota.bin` | Update per WLAN, wenn schon geflasht |

1. <https://web.esphome.io> in Chrome oder Edge öffnen, **Connect**, dann **Install** und die `factory.bin` wählen.
2. Klappt die Verbindung nicht: BOOT halten, kurz RESET drücken, BOOT loslassen.

Die Binärdateien enthalten **keine Zugangsdaten**. Gebaut mit ESPHome 2026.12.3.

## Einrichten

**WLAN:** Mit dem Hotspot `CatPrinter Setup` (Passwort `catprinter`) verbinden und im Portal das eigene WLAN eintragen.

> Die fertigen Binärdateien haben **kein OTA-Passwort**, und das Hotspot-Passwort ist öffentlich. Wer im selben Netz ist, kann neue Firmware aufspielen. Für den Dauerbetrieb besser selbst bauen und `password` setzen.

**Drucker koppeln:** Serielles Terminal mit 115200 Baud öffnen (PuTTY oder <https://googlechromelabs.github.io/serial-terminal/>), Drucker einschalten, Handy-App des Druckers schließen.

```
scan                      zeigt Bluetooth-Geräte mit MAC
mac AA:BB:CC:DD:EE:FF     Drucker verbinden (wird gespeichert)
test                      Testdruck
```

**Home Assistant:** Das gefundene ESPHome-Gerät hinzufügen. Den API-Schlüssel vergibt Home Assistant selbst.

## Drucken aus Home Assistant

```yaml
action: esphome.catprinter_print_text
data:
  message: "mdi:cart Einkaufen\n- Milch\n- Brot"
  size: medium      # small | medium | large
  align: left       # left | center | right
```

```yaml
action: esphome.catprinter_print_qr
data:
  message: "WIFI:T:WPA;S:NetzName;P:Passwort;;"
  size: medium      # small | medium | large
```

`esphome.catprinter_feed` mit `lines: 80` schiebt das Papier etwa 1 cm vor.

Läuft gerade ein Druck, wird ein neuer Auftrag verworfen. Ein Skript mit Warteschlange (Entitätsnamen ggf. anpassen):

```yaml
alias: Drucken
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

## Serielle Befehle

| Befehl | Wirkung |
| --- | --- |
| `help` | Übersicht |
| `scan` | gefundene BLE-Geräte |
| `mac <MAC>` | Drucker verbinden und speichern |
| `status` | Verbindung und freier Speicher |
| `test` | Testdruck |
| `text <Text>` | Text drucken, `\n` = neue Zeile |
| `qr <Text>` | QR-Code drucken |
| `size small\|medium\|large` | Schriftgröße |
| `align left\|center\|right` | Ausrichtung |
| `feed <Zeilen>` | Vorschub, 8 Zeilen = 1 mm |
| `energy <1–65535>` | Schwärzung, z. B. `0x6000` |
| `speed <1–255>` | Geschwindigkeitsbefehl des Druckers |
| `newmodel on\|off` | zusätzliches Startbyte für den GB03 |

`energy`, `speed` und `newmodel` gelten bis zum Neustart. Dauerhaft stehen sie in `config/catprinter.yaml` unter `cat_printer:` (`energy`, `speed`, `new_model`).

## Icons

Die Auswahl steht in [`tools/icons.txt`](tools/icons.txt). Nach Änderungen die Tabellen neu erzeugen und die Firmware bauen:

```bash
curl -LO https://raw.githubusercontent.com/Templarian/MaterialDesign-Webfont/v7.4.47/scss/_variables.scss
python3 -I tools/gen_icons.py _variables.scss
```

## Selbst bauen

Im Projektordner:

```bash
docker run --rm -v "$PWD/config":/config ghcr.io/esphome/esphome:2026.12.3 compile catprinter.yaml
# UART-Variante:
docker run --rm -v "$PWD/config":/config ghcr.io/esphome/esphome:2026.12.3 -s serial UART0 compile catprinter.yaml
```

Protokoll- und Icon-Tests auf dem PC:

```bash
g++ -std=c++17 -I config/components/cat_printer tests/test_protocol.cpp -o /tmp/t && /tmp/t
g++ -std=c++17 -I config/components/cat_printer tests/test_icons.cpp -o /tmp/t && /tmp/t
```

## Aufbau

| Pfad | Inhalt |
| --- | --- |
| `config/catprinter.yaml` | ESPHome-Konfiguration |
| `config/components/cat_printer` | Protokoll, Text-, Icon- und QR-Rendering, BLE-Versand |
| `config/components/cat_console` | serielle Befehle |
| `tools/` | Icon-Liste und Generator |
| `tests/` | Tests ohne Hardware |
| `firmware/` | fertige Binärdateien |

## Protokoll

BLE-Dienst `AE30`, Schreiben auf `AE01`, Meldungen auf `AE02`. Paket: `51 78 <Befehl> 00 <Länge 2 Byte> <Daten> <CRC8> FF`. Eine Bildzeile sind 48 Byte, Bit 0 ist das linke Pixel. Der Vorschub wird als Leerzeilen gesendet, damit er auch bei MX-Modellen funktioniert.

## Fehlersuche

- **Lange Zeilen drucken blasser:** Vermutlich reicht der Strom nicht, wenn viele Punkte gleichzeitig heizen. Akku laden, kräftiges Netzteil verwenden, kleinere oder nicht fette Schrift nehmen.
- **`speed` ändert nichts:** Die Referenzprojekte deuten den Befehl unterschiedlich; nicht jedes Modell reagiert darauf.
- **WLAN verbindet nicht (SuperMini):** `output_power: 8.5dB` in der YAML aktivieren.

## Quellen

Das Protokoll stammt aus diesen Reverse-Engineering-Projekten:

- [NaitLee/Cat-Printer](https://github.com/NaitLee/Cat-Printer)
- [rbaron/catprinter](https://github.com/rbaron/catprinter)

Verwendet außerdem [ESPHome](https://esphome.io), [qr-code-generator-library](https://github.com/wjtje/qr-code-generator-library), [Roboto Mono](https://fonts.google.com/specimen/Roboto+Mono) und [Material Design Icons](https://github.com/Templarian/MaterialDesign).
