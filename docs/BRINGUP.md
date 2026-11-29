# XIAO ESP32-C6 bring-up checklist (Christopher)

**Low-voltage USB device only. Do not connect an external 5 V supply to 3V3.
First flash and power-on are Christopher's operations.**

1. Inspect the D0–D4 and D8–D10 solder joints and confirm no shorts to 3V3,
   GND, USB, D5, or D6/D7.
2. Confirm switches connect D0/D1/D2/D3 to GND and each LED uses its documented
   D8/D9/D10/D4 output, correct polarity, and a 100 Ω series resistor.
3. Connect XIAO USB-C. Confirm it enumerates as native USB Serial/JTAG,
   normally `/dev/ttyACM0`.
4. Build and flash `firmware.factory.bin` at `0x0`, or use the PlatformIO
   upload command in `firmware/README.md`.
5. Run `scripts/provision.py --port /dev/ttyACM0`; enter credentials only at
   its hidden prompts. Confirm `COMMITTED` and the automatic restart.
6. Confirm `/health` on port 8090 and mDNS `posey-tube.local` without a token.
7. Confirm every `/pins` and `/toggles` request rejects a missing/wrong token.
8. Press and hold keys 1–4. Each press flips only its own `keyN` toggle once;
   release does not flip. In the default press mode, check that only the
   corresponding D8/D9/D10/D4 LED lights while held. Repeat rapidly to check
   contact-bounce rejection and inspect for unexpected boot glow.
9. POST flip and explicit value operations for key1/key2/key3/key4 and compare
   Bay Board's existing integration path. Check input `enabled=false/true`
   behavior. Separately QA a `LedMode::Value` build before selecting that mode.
10. Reboot by USB power cycle and confirm values/flips/source and input-enable
    states persist. Before NTP sync, a newly written `since` may be `""`.
11. Disconnect Wi-Fi for two minutes: keys must keep working and the service
    must reconnect afterward. Test OTA with `firmware.bin`: bad password,
    missing/wrong Origin, then the documented authenticated Origin request.
    Require the literal success response and post-reboot `/health`; an HTTP 200
    alone is not proof. Keep a tested USB recovery path available.
12. Record QA results in issue #12/PR. Do not claim OTA or hardware verification
    from a native test or compile result alone.
