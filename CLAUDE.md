# CLAUDE.md

This repo is MeshUSF: a phone-free standalone UI layer on top of stock MeshCore companion firmware, for USF CERT volunteers.

## Read these first, every session

1. [docs/meshusf/PLAN.md](docs/meshusf/PLAN.md): the project prompt, hard rules, UI spec and phases. Its Addendum overrides the original text where they differ.
2. [docs/meshusf/ARCHITECTURE.md](docs/meshusf/ARCHITECTURE.md): where things live in MeshCore (button, display, receive callbacks, send functions, acks, GPS, prefs), with file and line references.

Do not start work until you have read both.

## Quick facts

- Target board: Heltec Mesh Node T114 (nRF52840) with GPS. Test board: Heltec V3 (ESP32-S3). V4 is out of scope.
- Branch: `meshusf/v2`. Never push to `main`; changes reach `main` only by pull request. Ask before pushing anything.
- Build envs: `Heltec_v3_companion_radio_ble` (test) and `Heltec_t114_companion_radio_ble` (target).
- New code goes under `examples/companion_radio/meshusf/`. Hooks into existing files are minimal and marked `// MESHUSF`.
- All MeshUSF UI is behind `MESHUSF_UI`. With it off, firmware is exactly stock.
- No protocol, packet, routing or BLE companion protocol changes. Fixed-size memory only; no blocking delays in the loop.
- After every build, report RAM and flash for both envs against the previous build. Baselines are in ARCHITECTURE.md.
- Commit at the end of each phase and stop for a hardware test.
- If a pin, hardware detail, or MeshCore behaviour is unclear, stop and ask. Do not guess.
