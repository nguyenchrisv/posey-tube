# ESP32-C6 port and API compatibility

Issue #12 adds `firmware/` as the primary deployment target. The Python Pi
service remains in the repo as a legacy implementation and regression oracle.
Bay Board continues to use port 8090 and the same Bearer token, toggle routes,
pin-enable routes, and response fields.

## Ported surface

| Area | Legacy Pi service | XIAO ESP32-C6 |
|---|---|---|
| Toggle operations | #8 flip/value contract | `key1`–`key4`, same operations |
| Sources | `key`/`api` | Same |
| Debounce | 50 ms | Same, sampled every 5 ms |
| LED modes | press (default)/value | Same; `src/app_config.h` selects mode |
| Input enable | `/pins/<name>` | Same |
| Health | `{"ok":true,"version":...}` | Same plus firmware/IP/persistence diagnostics |
| Persistence | versioned JSON | CRC/versioned NVS snapshot |
| Host discovery | `posey-tube.local` | Same mDNS name |
| OTA | host deployment | HTTP update on `/update`, separate password |
| Direct loads | Pi GPIO outputs | Not fitted; indicator pins reject direct on/pulse |

The four inputs are `key1_sw`–`key4_sw`; their indicator outputs are
`key1_led`–`key4_led`. `all-off` clears load outputs without changing toggle
values or indicator feedback. This configuration has no non-indicator load
output, so `max_on_s` is not applicable; any future load output must add the
Pi service's monotonic auto-off enforcement before it can be enabled.
A watchdog/panic reset suppresses all four indicators without erasing values.

Pin objects contain `name`, `direction`, `on`, `enabled`, `since`, and
`label`. Toggle objects contain `name`, `label`, `value`, `since`, `flips`,
`source`, and `pressed`; `/toggles` additionally returns global `version`.
New `since` values are empty strings until NTP synchronizes, then ISO-8601 UTC.

## Verification boundary

Native tests exercise the portable state machine, storage codec, strict JSON
parsers, bearer authorization, and exact GPIO map. CI builds the factory and
OTA binaries. Christopher's bench check establishes that D0–D3 read keys 1–4
with clean pull-ups; LED visual/current QA is pending. Full HTTP, OTA,
reboot-persistence, Wi-Fi loss, and real LED behavior remain on-device QA
items. The agent has not flashed or powered the board.
