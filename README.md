# posey-tube

Onyx's GPIO gateway exposes configured pins as a small token-protected HTTP API so lab services like Bay Board can switch and read things. The primary target is now the Seeed XIAO ESP32-C6 firmware from issue #12. The original Raspberry Pi service remains in the repo as a legacy implementation and regression oracle.

Named after the Posey Tube between Oakland and Alameda. Wi-Fi/Bluetooth device bridging lives in [golden-gate](https://github.com/nguyenchrisv/golden-gate).

- Design: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- ESP32-C6 port and compatibility: [docs/ESP32C6.md](docs/ESP32C6.md)
- Firmware build, pin map, USB provisioning and OTA: [firmware/README.md](firmware/README.md)
- Christopher's on-device checklist: [docs/BRINGUP.md](docs/BRINGUP.md)
- Agent rules: [AGENTS.md](AGENTS.md)
- Pi dev: `pip install -e ".[dev]" && python -m pytest -q`
- Firmware dev: `python -m platformio test -e native --project-dir firmware && python -m platformio run -e xiao_esp32c6 --project-dir firmware`

**Safety:** Pi and XIAO GPIO are 3.3 V. Loads go through driver boards; mains only through certified enclosed modules or smart plugs. Power the XIAO by USB-C 5 V, never by applying 5 V to `3V3`. First flash, power-on and OTA hardware tests are Christopher's operations.
