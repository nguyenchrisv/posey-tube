# posey-tube XIAO ESP32-C6 firmware

PlatformIO / Arduino-ESP32 3.3.13 firmware for the Seeed XIAO ESP32-C6. It
replaces the Pi 2 B service without requiring a Bay Board API change.

## Confirmed wiring — do not renumber

| Function | XIAO header | GPIO | Firmware name | Electrical behavior |
|---|---|---:|---|---|
| Key 1 switch | D0 | GPIO0 | `key1_sw` | `INPUT_PULLUP`; wire switch to GND |
| Key 2 switch | D1 | GPIO1 | `key2_sw` | `INPUT_PULLUP`; wire switch to GND |
| Key 3 switch | D2 | GPIO2 | `key3_sw` | `INPUT_PULLUP`; wire switch to GND |
| Key 4 switch | D3 | GPIO21 | `key4_sw` | `INPUT_PULLUP`; wire switch to GND |
| Key 1 LED | D8 / SCK | GPIO19 | `key1_led` | GPIO → 100 Ω → anode; cathode → GND |
| Key 2 LED | D9 / MISO | GPIO20 | `key2_led` | GPIO → 100 Ω → anode; cathode → GND |
| Key 3 LED | D10 / MOSI | GPIO18 | `key3_led` | GPIO → 100 Ω → anode; cathode → GND |
| Key 4 LED | D4 / SDA | GPIO22 | `key4_led` | GPIO → 100 Ω → anode; cathode → GND |

Each key has one indicator LED. By default it lights while that debounced key
is pressed (`led_mode = "press"`); `value` mode is described below. D5/GPIO23
is spare. D6/D7 (GPIO16/17, UART0) and native USB GPIO12/13 are unused. This
map also avoids C6 strapping GPIO4/5/8/9/15. D4 consumes the normal I²C SDA
pin, so this configuration does not reserve an I²C bus.

Sources: [Seeed pinout](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map)
and the confirmed map on posey-tube #3. Christopher's bench test confirmed
keys 1–4 on D0–D3 with clean pull-ups; LED visual/current QA is still pending.

**Power:** use the XIAO USB-C 5 V input. Do not feed 5 V into `3V3`; all GPIO
is 3.3 V and not 5 V tolerant. Keep one 100 Ω resistor in series with every
LED. The previous Pi measurement is not a C6 current measurement, so check LED
current and boot glow during Christopher's hardware QA. No high-power loads
are fitted to this configuration.

## Build and test

Install PlatformIO, then from this directory:

```sh
python -m platformio test -e native
python -m platformio run -e xiao_esp32c6
```

The platform URL is pinned to pioarduino `55.03.313` (Arduino-ESP32 3.3.13),
not the moving `stable` URL. `ARDUINO_USB_CDC_ON_BOOT=1` selects the XIAO's
native USB Serial/JTAG. The build creates:

- `firmware.factory.bin`: complete image for first flash at offset `0x0`;
- `firmware.bin`: application-only image for OTA;
- `bootloader.bin` and `partitions.bin`: separate first-flash components.

No board is flashed or powered by CI or by the build command.

## First flash (Christopher)

The first flash and power-on are Christopher's operations. The tested XIAO
uses native USB Serial/JTAG, normally `/dev/ttyACM0` on Linux.

```sh
python -m platformio run -e xiao_esp32c6 -t upload --upload-port /dev/ttyACM0
```

Or flash the combined image with esptool 5.x:

```sh
esptool --chip esp32c6 -p /dev/ttyACM0 -b 460800 \
  write-flash 0x0 .pio/build/xiao_esp32c6/firmware.factory.bin
```

If auto-reset does not enter the ROM loader, hold BOOT, tap RESET, release
BOOT, then retry. Do not erase flash for an upgrade; provisioning and the
versioned toggle state live in NVS.

## USB provisioning

From the repository root, with the XIAO connected directly by USB:

```sh
python3 scripts/provision.py --port /dev/ttyACM0
```

The script uses only the Python standard library on Linux/macOS. It prompts
with hidden input for the Wi-Fi password, `POSEY_TUBE_TOKEN`, and a new OTA
password. The default SSID is `CCTW-IoT`; override with `--ssid`. It sends
values hex-encoded over USB, prints no secret, and writes no secret file.
`COMMIT` saves to NVS and reboots. To query status without entering secrets:

```sh
python3 scripts/provision.py --port /dev/ttyACM0 --status
```

The serial protocol is intentionally one-way for secret entry: responses are
only `OK`, `ERR ...`, or `COMMITTED`. Logs never contain credentials.

## API

The server listens on port **8090** and advertises `posey-tube.local` by mDNS.
`GET /health` is open; all `/pins`, `/toggles`, and `/all-off` requests require
`Authorization: Bearer <POSEY_TUBE_TOKEN>`, matching the Pi service.

- `GET /pins`, `GET /pins/<name>`
- `POST /pins/<name>` with `{"enabled":false}` for an input enable toggle;
  direct `on`/pulse requests are rejected on indicator-only pins
- `GET /toggles`, `GET /toggles/<name>`
- `POST /toggles/key1` with `{"flip":true}` or `{"value":true}`
  (also `key2`, `key3`, `key4`)
- `POST /all-off`

Each toggle has `name`, `label`, `value`, `since`, `flips`, `source`, and
`pressed`. The collection also has the global `version`. Pin responses retain
`name`, `direction`, `on`, `enabled`, `since`, and `label`. `/health` retains
the Pi's `ok` and `version` and adds `firmware_version`, `uptime_s`, `ip`, and
`persistence_ok`.
The network service is plain HTTP on the trusted lab LAN, like the Pi service;
it is not Internet-facing. The 2 KiB application body limit is applied after
Arduino `WebServer` buffering, so it is not an Internet-facing DoS defense.

`/health` includes `persistence_ok`. NVS initialization/write failure makes
health return 503 with `ok:false`; subsequent durable mutations are rejected.
If a commit itself fails after a mutation, the API returns 503 and warns that
the visible change is volatile until reboot rather than claiming it was saved.

Before bringing up the XIAO, stop the legacy Pi service so both devices cannot
use the same address. Christopher/Richard must add the XIAO's MAC address to
the CCTW-IoT allowlist and update the existing DHCP reservation for
**10.0.0.25** to that MAC. The MAC can be read during the USB flash workflow
with `esptool -p /dev/ttyACM0 read-mac`; it is not a secret. Keep mDNS
`posey-tube.local` as the service name while the reservation is changed.

### LED mode

`src/app_config.h` sets `kLedMode = LedMode::Press`, the #8 default. Change it
to `LedMode::Value` and rebuild/OTA if Christopher wants each LED to show its
persisted toggle value instead. There is deliberately no unauthenticated LED
mode endpoint. All four LEDs are driven low before NVS/Wi-Fi initialization.

## OTA

After the first USB flash and provisioning, browse to
`http://posey-tube.local:8090/update`, or POST the application binary:

```sh
curl --fail-with-body --user admin \
  -H 'Origin: http://posey-tube.local:8090' \
  -F 'firmware=@firmware/.pio/build/xiao_esp32c6/firmware.bin;type=application/octet-stream' \
  http://posey-tube.local:8090/update
```

`curl --user admin` prompts for the OTA password without putting it in shell
history or the process list. `HTTPUpdateServer` requires the exact Origin
header above. It returns HTTP 200 for some upload/origin errors, so require an
`Update Success! Rebooting...` response and verify `/health` after reboot;
`--fail-with-body` alone is not sufficient.

OTA uses HTTP Basic authentication with the separate OTA password, not the API
Bearer token. The partition table has two OTA application slots and no SPIFFS;
ArduinoOTA filesystem mode is therefore not supported. Test the application
binary with native tests and a C6 build before uploading. Keep USB recovery
available. OTA success and rollback behavior require Christopher's on-device
QA; compilation alone does not prove them.

## Runtime and safety behavior

- Switches are sampled every 5 ms; a press needs 50 ms stable low and fires
  once. In press mode, each key's LED follows its own debounced press. In
  value mode, it follows its own persisted value, including API changes.
- Toggle values, flips, source, and enable states persist in a CRC-protected,
  versioned NVS snapshot. A newly written `since` is an empty string until NTP
  has synchronized; it becomes an ISO-8601 UTC timestamp afterward.
- Boot drives all external LEDs low before Wi-Fi. A watchdog/panic reset leaves
  the API values intact but suppresses all four indicators (all-off), matching
  the #8 safe crash behavior.
- Wi-Fi reconnects in the background. Keys remain functional without Wi-Fi;
  `/health` becomes reachable when the network reconnects.
