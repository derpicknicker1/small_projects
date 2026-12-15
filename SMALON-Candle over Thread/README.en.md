# SMÅLOM Candle with nRF52840 SuperMini, ESPHome and Thread

Dec 15, 2026 @Flow

*Deutsche Version: [README.md](README.md)*

The battery-powered IKEA LED candle SMÅLOM (14 cm, 2× AA) becomes a Thread light in Home Assistant using an nRF52840 SuperMini: on/off, dimmable, with a flicker effect and battery voltage. After a rework of the power supply, it draws about 35 µA when off instead of 883 µA.

## Overview

This is based on the project [ikea-smalom-kerze-nrf52840](https://github.com/carsten19/carstensworld/tree/main/ikea-smalom-kerze-nrf52840) by Carsten's World, which uses a Seeed XIAO nRF52840. This variant uses an inexpensive SuperMini board (nice!nano compatible) instead, and therefore needs a different board definition and a hardware modification.

It also adds flicker controls and profiles in Home Assistant, plus voice control via Alexa through Emulated Hue.

## Hardware

| Part | Value / Type | Purpose |
| --- | --- | --- |
| Candle | [IKEA SMÅLOM block candle](https://www.ikea.com/de/de/p/smalom-blockkerze-led-batteriebetrieben-weiss-50611593/), 14 cm, 2× AA | Housing, LED, battery compartment |
| Board | [nRF52840 SuperMini](https://www.amazon.de/dp/B0HBWPF66F) (nice!nano compatible, UF2 bootloader) | Control, Thread radio |
| Transistor | BC547B (NPN) | Switches the LED |
| Base resistor | 2.2 kΩ (red-red-red) | GPIO → base |
| LED series resistor | 50 Ω (2× 100 Ω in parallel) | Limits the LED current |
| Wire | Enameled copper wire | Bridge for the power-saving mod |

The board replaces the candle's electronics; the LED and battery compartment are reused.

## Wiring the Candle

The LED is switched on the low side by the BC547B, driven from pin P0.11.

| From | To |
| --- | --- |
| Supply + (see power-saving mod) | 50 Ω → LED + |
| LED − | BC547B collector (C) |
| BC547B emitter (E) | GND |
| P0.11 | 2.2 kΩ → BC547B base (B) |

BC547B with the flat, labeled side facing you and the legs pointing down: C – B – E from left to right.

The pin labels on the SuperMini are tiny and easy to mix up. A first attempt with P1.00 failed; P0.11 was correct. Every nRF52840 GPIO supports PWM.

## Power-Saving Mod of the SuperMini

Without the mod, the candle drew 883 µA when off, even though the firmware was already set up for low power. The extra current came from the board's supply circuit. After the mod, the batteries feed the chip directly, and the idle current is 35–40 µA.

1. Remove the ME6217 voltage regulator (SOT-23-5) from the board.
2. Remove the MOSFET (SOT-23, no part number in the schematic) between the battery/USB side and VDDH. Removing it completely is easier than lifting one leg.
3. Bridge VDDH to VDD\_NRF (enameled copper wire). The chip then runs in normal voltage mode directly from the batteries.
4. Solder battery plus to this common node, for example to the freed-up MOSFET pad. Strain-relieve the wire with hot glue and route it to the positive contact of the battery compartment.

**Finding the test points** (USB connected, before the mod, measured against GND):

| Voltage | Net | Feed here? |
| --- | --- | --- |
| approx. 5 V | VBUS (USB input capacitor) | no |
| approx. 4.3–4.4 V | VDDH | yes, after the mod |
| approx. 3.3–3.5 V | VDD\_NRF (decoupling capacitors at the chip, incl. 4.7 µF) | yes, after the mod |
| approx. 1.2 V | DEC4 / internal core voltage | no |

Never connect anything to the inductor of the internal DC/DC converter or to DEC4. Before bridging, use a continuity tester to make sure the VDD\_NRF capacitors are really connected.

**Consequences of the mod:** USB no longer powers the board and only carries data. Batteries must therefore be inserted for flashing.

## ESPHome Configuration

The firmware runs on the ESPHome platform `nrf52` with OpenThread. For the SuperMini, the board definition `adafruit_itsybitsy_nrf52840` is used, which the ESPHome documentation itself names for this board.

Power-saving settings:

- `nrf52_low_power` with `disable_usb_uart: true` turns off the firmware's USB serial and UART0. That's why there is no `logger` (otherwise an error; alternatively `baud_rate: 0`).
- Thread as `device_type: MTD` with `poll_period: 1s`.
- Main loop only once per second when off, every 16 ms while flickering.
- `dcdc: true` (the board doesn't boot with it; remove it again).
- `max_power: 70%` limits brightness and current.

The flicker can be adjusted directly in Home Assistant with four controls and a profile (Ruhig = calm, Normal, Zugluft = draft).

The entity names in the configuration are German, as used in the original setup.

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
    pin: P0.11        # -> 2.2 kOhm -> base of BC547B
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

The four controls are: Flackerstärke (flicker strength), Windstöße (gusts), Tiefe der Einbrüche (depth of dips) and Unruhe (restlessness).

**Flashing:** Quickly tap RST to GND twice (double reset). The board then shows up as a UF2 drive and a COM port. Drag the UF2 file onto the drive, or flash directly from ESPHome via the COM port. After the mod, batteries must be inserted for this.

**In Home Assistant:** Once the device is on the Thread network, add the ESPHome integration; if it doesn't appear automatically, use `kerze-1.local` or the IPv6 address as the host.

## Optional Extensions

Two extensions for the candle's YAML. Both are tested but not required for the basic build.

### Setting the Maximum Brightness in Home Assistant

Instead of a fixed `max_power: 70%` in the output, the upper limit becomes a configuration entity in Home Assistant. It only appears in the device settings next to the flicker controls, not on the dashboard. Below that limit, you dim as usual.

Add the entry to the existing `number:` block and remove `max_power` from the `output` block:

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

`max_power` limits the PWM duty cycle; the transistor always switches fully on. Going from 70 to 100 % hardly makes the candle look brighter, because the eye perceives brightness logarithmically. It only gets noticeably brighter with a smaller series resistor.

### Starting the Bootloader with a Button

A button in Home Assistant restarts the board directly into the UF2 bootloader, without a double reset using tweezers. It writes the value 0x57 to the GPREGRET register and triggers a reset; the Adafruit bootloader then stays in UF2 mode.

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

If the compiler doesn't know `NRF_POWER`, include the header file `nrf.h` via `includes` under `esphome:`.

While in the bootloader, the candle is not on the Thread network and draws more current. It leaves the bootloader when flashed, when RST is tapped to GND once, or when power is briefly removed.

## Alexa Control via Emulated Hue

Alexa switches and dims the candle locally and for free: Home Assistant pretends to be a Hue Bridge via Emulated Hue. Emulated Hue is only available via YAML, not as an integration in the UI.

Add this to Home Assistant's `configuration.yaml`, at the top level:

```yaml
emulated_hue:
  listen_port: 80
  expose_by_default: false
  entities:
    light.kerze_1_kerze:
      hidden: false
```

1. Check the candle's entity ID (Settings → Entities, here `light.kerze_1_kerze`).
2. Under Developer Tools, run "Check configuration".
3. Fully restart Home Assistant (reloading the YAML is not enough).
4. "Alexa, discover devices."

Port 80 matters; otherwise newer Echo devices won't find anything. After that, commands like "Alexa, set Kerze to 50 percent" work.

## Measurements

| State | Current (at 2× AA) |
| --- | --- |
| Original electronics, on (according to Carsten's World) | 15.1 mA |
| This candle, on (flickering) | 3–5 mA |
| This candle, off, before the mod | 883 µA |
| This candle, off, after the mod | 35–40 µA |

In the µA range, the multimeter has a noticeable internal resistance: start in the mA range and only switch once the board is running. Because Thread wakes up briefly every second, the reading fluctuates.

## Warnings

- **No lithium AA cells.** The batteries are connected directly to the chip. Fresh lithium AA cells together supply about 3.6 V, which is the maximum for the nRF52840. Alkaline (approx. 3.2 V when fresh) and NiMH are fine.
- **No reverse-polarity protection.** Two cells inserted the wrong way round will probably destroy the board. A Schottky diode (e.g. 1N5817) in the positive line helps, but costs a few tenths of a volt.
- **Before the mod:** Never connect USB and batteries at the same time. Otherwise the charging chip would try to charge the AA cells.

## Pitfalls

- On the first SuperMini, the reset pin didn't respond and no COM port appeared; a second board from the same pack worked right away.
- The double reset has to be very fast, like a double-click.
- Many USB cables are charge-only cables without data lines.
- The UF2 drive shows about 32 MB. It's just a virtual drive; the chip has 1 MB of flash.
- ESPHome builds for nRF52 take a few minutes. It's faster locally (`pip install esphome`, `esphome run kerze.yaml`) or with more CPU cores.
- On 3 V from the batteries, the LED is a bit dimmer than on USB. It gets brighter with a smaller series resistor or a higher `max_power`.

## Open Points

- Include the SuperMini schematic as a file.
- OTA updates over Thread (`zephyr_mcumgr`) require MCUboot instead of the Adafruit UF2 bootloader; so far, flashing is done via USB.
- Optionally, a small component could be tested that uses the overlay `&qspi { status = "disabled"; };` to disable the QSPI block, which the ItsyBitsy definition enables for flash memory that isn't present.

## Sources

- [Carsten's World: Making the IKEA SMÅLOM smart (XIAO nRF52840, ESPHome)](https://github.com/carsten19/carstensworld/tree/main/ikea-smalom-kerze-nrf52840)
- [nrf52\_low\_power component (esphome-bthome)](https://github.com/carsten19/esphome-bthome)
- [ESPHome: NRF52 Platform](https://esphome.io/components/nrf52/)
