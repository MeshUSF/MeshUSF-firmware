# MeshUSF Firmware

MeshUSF is a student-led project developing off-grid emergency communication and coordination tools for the USF Community Emergency Response Team (CERT). It is developed by SCOPE in partnership with ACM at the University of South Florida.

This repository contains the firmware component of MeshUSF, supporting the [MeshUSF mobile application](https://github.com/MeshUSF/MeshUSF-client) through LoRa-based mesh networking.

## Built on

MeshUSF Firmware extends [MeshCore](https://github.com/meshcore-dev/MeshCore), an open-source C++ library providing lightweight multi-hop packet routing for decentralized communication networks.

This repository is independently maintained while retaining the original MeshCore codebase and incorporating upstream updates. Development will focus on firmware modifications driven by CERT operational needs and MeshUSF application requirements.

## Target hardware

MeshUSF primarily targets:

-  **Heltec Mesh Node T114** — nRF52840
- **Heltec WiFi LoRa 32 V3** — ESP32-S3
- **Heltec WiFi LoRa 32 V4** — ESP32-S3

Other hardware configurations inherited from MeshCore remain available.

## Getting started

Install [PlatformIO](https://platformio.org/) in [Visual Studio Code](https://code.visualstudio.com/), clone this repository, and select the appropriate build environment for your device.

For firmware architecture, build instructions, hardware compatibility, and protocol documentation, refer to:

- [MeshCore repository](https://github.com/meshcore-dev/MeshCore)
- [MeshCore documentation](https://docs.meshcore.io)
- [Official MeshCore Flasher](https://meshcore.io/flasher) (upstream firmware)

## Contributing

Contributions are welcome from USF students and the wider community. To get involved, email [meshusf@gmail.com](mailto:meshusf@gmail.com).

Contributors should follow existing MeshCore coding conventions, develop changes on dedicated branches, and submit pull requests for review.

## Credits and license

MeshUSF Firmware builds on the work of the [MeshCore](https://github.com/meshcore-dev/MeshCore) founders and contributors.

This project is distributed under the [MIT License](license.txt). The original copyright notice and full license terms are preserved.