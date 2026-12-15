# SMÅLOM-Kerze mit nRF52840 SuperMini, ESPHome und Thread

Dec 15, 2026 @Flow

Die batteriebetriebene IKEA-LED-Kerze SMÅLOM (14 cm, 2× AA) wird mit einem nRF52840 SuperMini zum Thread-Licht in Home Assistant: an/aus, dimmbar, mit Flacker-Effekt und Batteriespannung. Nach einem Umbau der Stromversorgung zieht sie im Aus-Zustand etwa 35 µA statt 883 µA.

## Überblick

Grundlage ist das Projekt [ikea-smalom-kerze-nrf52840](https://github.com/carsten19/carstensworld/tree/main/ikea-smalom-kerze-nrf52840) von Carsten's World. Dort steckt ein Seeed XIAO nRF52840 drin. Diese Variante nutzt stattdessen ein günstiges SuperMini-Board (nice!nano-kompatibel) und braucht deshalb eine andere Board-Definition und einen Hardware-Umbau.

Ergänzt wurden außerdem Flacker-Regler und Profile in Home Assistant sowie die Sprachsteuerung per Alexa über Emulated Hue.

## Hardware

| Teil | Wert / Typ | Zweck |
| --- | --- | --- |
| Kerze | [IKEA SMÅLOM Blockkerze](https://www.ikea.com/de/de/p/smalom-blockkerze-led-batteriebetrieben-weiss-50611593/), 14 cm, 2× AA | Gehäuse, LED, Batteriefach |
| Board | [nRF52840 SuperMini](https://www.amazon.de/dp/B0HBWPF66F) (nice!nano-kompatibel, UF2-Bootloader) | Steuerung, Thread-Funk |
| Transistor | BC547B (NPN) | schaltet die LED |
| Basiswiderstand | 2,2 kΩ (Rot-Rot-Rot) | GPIO → Basis |
| LED-Vorwiderstand | 50 Ω (2× 100 Ω parallel) | Strombegrenzung der LED |
| Draht | Kupferlackdraht | Brücke beim Stromspar-Umbau |

Die Elektronik der Kerze ersetzt das Board; LED und Batteriefach werden weiter genutzt.

## Verdrahtung der Kerze

Die LED wird über den BC547B auf der Minusseite geschaltet, angesteuert von Pin P0.11.

| Von | Nach |
| --- | --- |
| Versorgung + (siehe Stromspar-Umbau) | 50 Ω → LED + |
| LED − | BC547B Kollektor (C) |
| BC547B Emitter (E) | GND |
| P0.11 | 2,2 kΩ → BC547B Basis (B) |

BC547B mit der flachen, beschrifteten Seite nach vorn und den Beinen nach unten: C – B – E von links nach rechts.

Die Pin-Beschriftung auf dem SuperMini ist winzig und leicht zu verwechseln. Erst ein Versuch mit P1.00 schlug fehl, richtig war P0.11. Jeder nRF52840-GPIO kann PWM.

## Stromspar-Umbau des SuperMini

Ohne Umbau zog die Kerze im Aus-Zustand 883 µA, obwohl die Firmware schon auf Stromsparen eingestellt war. Der Mehrverbrauch kam von der Versorgungsschaltung des Boards. Nach dem Umbau speisen die Batterien den Chip direkt, und der Ruhestrom liegt bei 35–40 µA.

1. Spannungsregler ME6217 (SOT-23-5) vom Board entfernen.
2. Den MOSFET (SOT-23, im Schaltplan ohne Typangabe) zwischen Batterie-/USB-Seite und VDDH entfernen. Ganz runternehmen ist einfacher als ein Beinchen anzuheben.
3. VDDH mit VDD\_NRF brücken (Kupferlackdraht). Damit läuft der Chip im normalen Spannungsmodus direkt an den Batterien.
4. Batterie-Plus an diesen gemeinsamen Knoten löten, zum Beispiel an das frei gewordene MOSFET-Pad. Den Draht mit Heißkleber entlasten und zum Pluskontakt des Batteriefachs führen.

**Messpunkte finden** (USB angesteckt, vor dem Umbau, gegen GND gemessen):

| Spannung | Netz | Einspeisen? |
| --- | --- | --- |
| ca. 5 V | VBUS (USB-Eingangskondensator) | nein |
| ca. 4,3–4,4 V | VDDH | ja, nach dem Umbau |
| ca. 3,3–3,5 V | VDD\_NRF (Entkoppelkondensatoren am Chip, u. a. 4,7 µF) | ja, nach dem Umbau |
| ca. 1,2 V | DEC4 / interne Kernspannung | nein |

An die Spule des internen DC/DC-Wandlers und an DEC4 nie etwas anschließen. Vor dem Brücken per Durchgangsprüfer kontrollieren, dass die VDD\_NRF-Kondensatoren wirklich verbunden sind.

**Folgen des Umbaus:** USB versorgt das Board nicht mehr, sondern liefert nur noch Daten. Zum Flashen müssen deshalb Batterien eingelegt sein.

## ESPHome-Konfiguration

Die Firmware läuft auf der ESPHome-Plattform `nrf52` mit OpenThread. Für den SuperMini wird die Board-Definition `adafruit_itsybitsy_nrf52840` verwendet, die die ESPHome-Doku selbst für dieses Board nennt.

Stromspar-Einstellungen:

- `nrf52_low_power` mit `disable_usb_uart: true` schaltet USB-Seriell und UART0 der Firmware ab. Deshalb gibt es keinen `logger` (sonst Fehler; alternativ `baud_rate: 0`).
- Thread als `device_type: MTD` mit `poll_period: 1s`.
- Hauptschleife im Aus-Zustand nur 1× pro Sekunde, beim Flackern alle 16 ms.
- `dcdc: true` (startet das Board nicht, wieder entfernen).
- `max_power: 70%` begrenzt Helligkeit und Strom.

Das Flackern ist über vier Regler und ein Profil (Ruhig, Normal, Zugluft) direkt in Home Assistant einstellbar.

```yaml
external_components:
  - source: github://carsten19/esphome-bthome@v0.4.1-nrf52
    components: [nrf52_low_power]

nrf52_low_power:
  disable_usb_uart: true

esphome:
  name: kerze-1
  friendly_name: Kerze 1
  on_boot:
    - priority: -100
      then:
        - lambda: 'App.set_loop_interval(1000);'

nrf52:
  board: adafruit_itsybitsy_nrf52840
  dcdc: true

network:
  enable_ipv6: true

api:
  encryption:
    key: !secret api_encryption_key

openthread:
  tlv: !secret openthread_tlv
  device_type: MTD
  poll_period: 1s

output:
  - platform: zephyr_pwm
    id: out_led
    pin: P0.11        # -> 2,2 kOhm -> Basis BC547B
    frequency: 5kHz
    max_power: 70%

light:
  - platform: monochromatic
    id: kerze
    name: "Kerze"
    output: out_led
    default_transition_length: 0s
    restore_mode: RESTORE_DEFAULT_OFF
    on_turn_on:
      - lambda: 'App.set_loop_interval(16);'
      - light.control:
          id: kerze
          effect: "Kerze"
    on_turn_off:
      - lambda: 'App.set_loop_interval(1000);'
    effects:
      - lambda:
          name: "Kerze"
          update_interval: 30ms
          lambda: |-
            const float TIEFE    = id(fl_staerke).state / 100.0f;
            const float DIP_RATE = id(fl_windstoesse).state / 100.0f;
            const float DIP_AUF  = 1.0f - id(fl_einbruch).state / 100.0f;
            const float WEICH    = id(fl_unruhe).state / 100.0f;
            static float cur = 0.7f, tgt = 0.7f, base = 0.7f;
            static int hold = 0;
            base += (random_float() - 0.5f) * 0.02f;
            base = clamp(base, 0.45f, 0.85f);
            if (--hold <= 0) {
              tgt = clamp(base + (random_float() - 0.5f) * 2.0f * TIEFE, 0.08f, 1.0f);
              hold = 3 + random_uint32() % 6;
              if (random_float() < DIP_RATE) cur *= DIP_AUF;
            }
            cur += (tgt - cur) * WEICH;
            id(out_led).set_level(cur * cur * id(kerze).current_values.get_brightness());

sensor:
  - platform: adc
    pin: VDD
    id: vdd
    name: "Batteriespannung"
    update_interval: 1h
    accuracy_decimals: 2

number:
  - platform: template
    id: fl_staerke
    name: "Flackerstärke"
    icon: mdi:candle
    entity_category: config
    unit_of_measurement: "%"
    min_value: 0
    max_value: 60
    step: 1
    initial_value: 40
    restore_value: true
    optimistic: true
  - platform: template
    id: fl_windstoesse
    name: "Windstöße"
    icon: mdi:weather-windy
    entity_category: config
    unit_of_measurement: "%"
    min_value: 0
    max_value: 30
    step: 1
    initial_value: 6
    restore_value: true
    optimistic: true
  - platform: template
    id: fl_einbruch
    name: "Tiefe der Einbrüche"
    icon: mdi:arrow-collapse-down
    entity_category: config
    unit_of_measurement: "%"
    min_value: 0
    max_value: 90
    step: 5
    initial_value: 50
    restore_value: true
    optimistic: true
  - platform: template
    id: fl_unruhe
    name: "Unruhe"
    icon: mdi:sine-wave
    entity_category: config
    unit_of_measurement: "%"
    min_value: 5
    max_value: 100
    step: 1
    initial_value: 20
    restore_value: true
    optimistic: true

select:
  - platform: template
    name: "Flackerprofil"
    icon: mdi:candle
    entity_category: config
    options: ["Ruhig", "Normal", "Zugluft"]
    initial_option: "Normal"
    restore_value: true
    optimistic: true
    set_action:
      - lambda: |-
          float v[4];
          if (x == "Ruhig")        { v[0] = 20; v[1] = 2;  v[2] = 30; v[3] = 12; }
          else if (x == "Zugluft") { v[0] = 55; v[1] = 14; v[2] = 65; v[3] = 40; }
          else                     { v[0] = 40; v[1] = 6;  v[2] = 50; v[3] = 20; }
          id(fl_staerke).make_call().set_value(v[0]).perform();
          id(fl_windstoesse).make_call().set_value(v[1]).perform();
          id(fl_einbruch).make_call().set_value(v[2]).perform();
          id(fl_unruhe).make_call().set_value(v[3]).perform();
```

**Flashen:** RST zweimal schnell gegen GND tippen (Doppel-Reset). Das Board meldet sich dann als UF2-Laufwerk und COM-Port. Die UF2-Datei aufs Laufwerk ziehen oder direkt aus ESPHome über den COM-Port flashen. Nach dem Umbau müssen dabei Batterien eingelegt sein.

**In Home Assistant:** Ist das Gerät im Thread-Netz, die ESPHome-Integration hinzufügen; falls es nicht automatisch erscheint, mit `kerze-1.local` oder der IPv6-Adresse als Host.

## Optionale Ergänzungen

Zwei Erweiterungen für die YAML der Kerze. Beide sind getestet, aber für den Grundaufbau nicht nötig.

### Maximale Helligkeit in Home Assistant einstellen

Statt `max_power: 70%` fest im Output steht die Obergrenze als Konfigurations-Entität in Home Assistant. Sie erscheint nur in den Geräteeinstellungen bei den Flacker-Reglern, nicht auf dem Dashboard. Darunter dimmt man wie gewohnt.

Den Eintrag in den bestehenden `number:`-Block einfügen und `max_power` aus dem `output`-Block entfernen:

```yaml
  - platform: template
    id: max_hell
    name: "Maximale Helligkeit"
    entity_category: config
    unit_of_measurement: "%"
    min_value: 10
    max_value: 100
    step: 5
    initial_value: 70
    restore_value: true
    optimistic: true
    on_value:
      - output.set_max_power:
          id: out_led
          max_power: !lambda 'return x / 100.0;'
```

`max_power` begrenzt das PWM-Tastverhältnis; der Transistor schaltet immer voll durch. Von 70 auf 100 % wirkt die Kerze kaum heller, weil das Auge Helligkeit logarithmisch wahrnimmt. Deutlich heller wird sie nur mit kleinerem Vorwiderstand.

### Bootloader per Button starten

Ein Button in Home Assistant startet das Board direkt im UF2-Bootloader, ohne Doppel-Reset mit der Pinzette. Er schreibt den Wert 0x57 in das Register GPREGRET und löst einen Neustart aus; der Adafruit-Bootloader bleibt dann im UF2-Modus.

```yaml
button:
  - platform: template
    name: "Bootloader starten"
    entity_category: config
    on_press:
      - lambda: |-
          NRF_POWER->GPREGRET = 0x57;
          NVIC_SystemReset();
```

Kennt der Compiler `NRF_POWER` nicht, unter `esphome:` die Header-Datei `nrf.h` per `includes` einbinden.

Im Bootloader ist die Kerze nicht im Thread-Netz und zieht mehr Strom. Heraus kommt sie durch Flashen, einmal RST gegen GND tippen oder kurz Strom weg.

## Alexa-Steuerung über Emulated Hue

Alexa schaltet und dimmt die Kerze lokal und kostenlos: Home Assistant gibt sich per Emulated Hue als Hue-Bridge aus. Emulated Hue gibt es nur per YAML, nicht als Integration in der Oberfläche.

In die `configuration.yaml` von Home Assistant, auf oberster Ebene:

```yaml
emulated_hue:
  listen_port: 80
  expose_by_default: false
  entities:
    light.kerze_1_kerze:
      hidden: false
```

1. Entitäts-ID der Kerze prüfen (Einstellungen → Entitäten, hier `light.kerze_1_kerze`).
2. Unter Entwicklerwerkzeuge „Konfiguration prüfen“.
3. Home Assistant komplett neu starten (Neuladen der YAML reicht nicht).
4. „Alexa, suche Geräte.“

Port 80 ist wichtig, sonst finden neuere Echo-Geräte nichts. Danach funktioniert zum Beispiel „Alexa, stell Kerze auf 50 Prozent“.

## Messwerte

| Zustand | Strom (bei 2× AA) |
| --- | --- |
| Original-Elektronik, an (laut Carsten's World) | 15,1 mA |
| Diese Kerze, an (Flackern) | 3–5 mA |
| Diese Kerze, aus, vor dem Umbau | 883 µA |
| Diese Kerze, aus, nach dem Umbau | 35–40 µA |

Im µA-Bereich hat das Multimeter einen spürbaren Innenwiderstand: im mA-Bereich starten und erst bei laufendem Board umschalten. Weil Thread jede Sekunde kurz aufwacht, schwankt die Anzeige.

## Warnungen

- **Keine Lithium-AA-Zellen.** Die Batterien liegen direkt am Chip. Frische Lithium-AA liefern zusammen rund 3,6 V, das ist das Maximum des nRF52840. Alkaline (ca. 3,2 V frisch) und NiMH sind unkritisch.
- **Kein Verpolschutz.** Zwei falsch eingelegte Zellen zerstören vermutlich das Board. Optional hilft eine Schottky-Diode (z. B. 1N5817) in der Plusleitung, kostet aber einige Zehntel Volt.
- **Vor dem Umbau:** USB und Batterien nie gleichzeitig. Der Ladechip würde sonst versuchen, die AA-Zellen zu laden.

## Stolpersteine

- Beim ersten SuperMini reagierte der Reset-Pin nicht und es gab keinen COM-Port; ein zweites Board aus derselben Packung funktionierte sofort.
- Der Doppel-Reset muss sehr schnell sein, wie ein Doppelklick.
- Viele USB-Kabel sind reine Ladekabel ohne Datenleitungen.
- Das UF2-Laufwerk zeigt ca. 32 MB an. Das ist nur ein virtuelles Laufwerk; der Chip hat 1 MB Flash.
- ESPHome-Builds für nRF52 dauern einige Minuten. Lokal (`pip install esphome`, `esphome run kerze.yaml`) oder mit mehr CPU-Kernen geht es schneller.
- Mit 3 V aus den Batterien leuchtet die LED etwas dunkler als an USB. Heller wird sie mit kleinerem Vorwiderstand oder höherem `max_power`.

## Offene Punkte

- Schaltplan des SuperMini als Datei beilegen.
- OTA-Updates über Thread (`zephyr_mcumgr`) brauchen MCUboot statt des Adafruit-UF2-Bootloaders; bisher wird per USB geflasht.
- Optional getestet werden kann eine kleine Komponente, die per Overlay `&qspi { status = "disabled"; };` den QSPI-Block abschaltet, den die ItsyBitsy-Definition für einen nicht vorhandenen Flash aktiviert.

## Quellen

- [Carsten's World: IKEA SMÅLOM smart machen (XIAO nRF52840, ESPHome)](https://github.com/carsten19/carstensworld/tree/main/ikea-smalom-kerze-nrf52840)
- [nrf52\_low\_power-Komponente (esphome-bthome)](https://github.com/carsten19/esphome-bthome)
- [ESPHome: NRF52 Platform](https://esphome.io/components/nrf52/)
