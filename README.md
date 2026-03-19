<div align="center">

# RatDeck TDM

**Dual-protocol Reticulum + Meshtastic firmware for LilyGo T-Deck Plus**

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)
[![Version](https://img.shields.io/badge/version-2.0.0--TDM-green.svg)]()
[![Platform](https://img.shields.io/badge/platform-ESP32--S3-orange.svg)]()

</div>

Fork of [ratspeak/ratdeck](https://github.com/ratspeak/ratdeck) adding **standard LXMF link-based messaging** (compatible with Sideband and RNode), an improved UI, and work-in-progress Meshtastic monitoring via time-division multiplexing.

## Features

- **LXMF link-based messaging** — bidirectional, end-to-end encrypted, compatible with Sideband (Android/Desktop) and Python LXMF clients
- **Propagation node fallback** — automatic fallback when direct link delivery fails
- **NodePicker** — browse known Reticulum destinations instead of typing hashes manually
- **AddContact screen** — add contacts by pasting their LXMF hash
- **EU868 SF8 / BW125kHz defaults** — matches standard Sideband/RNode radio configuration out of the box
- **Extended settings** — radio mode selection, Sideband preset toggle, TDM configuration
- **M5Launcher support** — flash via SD card, return to launcher from firmware

## Work in Progress

- **Meshtastic RX monitoring** — passive Meshtastic packet capture via RadioArbitrator TDM
- **MeshtasticHandler** — decode and display mesh traffic on dedicated Mesh screen
- **T-Deck Plus hardware optimizations** — power management, peripheral tuning

## Installation

### Option 1: M5Launcher (recommended)

1. Download `ratdeck_tdm_2.0.0_launcher.bin` from [Releases](https://github.com/LiamJ74/ratdeck-tdm/releases)
2. Copy to your SD card
3. Flash from M5Launcher menu

### Option 2: USB direct flash

1. Download `ratdeck_tdm_2.0.0_full.bin` from [Releases](https://github.com/LiamJ74/ratdeck-tdm/releases)
2. Flash with esptool:
```bash
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 ratdeck_tdm_2.0.0_full.bin
```

### Option 3: Build from source

```bash
git clone https://github.com/LiamJ74/ratdeck-tdm.git
cd ratdeck-tdm
pip install platformio
# For M5Launcher binary:
pio run -e ratdeck_launcher
# For USB direct flash binary:
pio run -e ratdeck_915
```

## Tested With

| Setup | Status |
|-------|--------|
| T-Deck Plus ↔ Sideband Android (RNode BT) | Working |
| T-Deck Plus ↔ Python LXMF (rnsd + RNode USB) | Working |
| T-Deck Plus ↔ T-Deck Plus (LoRa direct) | Working |
| Propagation node fallback | Working |

## Usage

On first boot, the device generates a Reticulum identity and shows a name input screen. Your LXMF address (32-character hex) is what you share with contacts.

Navigate tabs with the trackball: **Home, Contacts, Messages, Mesh, Settings**.

See the original [ratdeck docs](docs/) for general usage, hotkeys, and architecture.

## Roadmap

- [ ] Meshtastic RX decoding and display
- [ ] TDM time-slot tuning for dual-protocol reliability
- [ ] Meshtastic TX support (send to mesh network)
- [ ] Power management optimizations for T-Deck Plus
- [ ] OTA update support

## Credits

- **[ratspeak/ratdeck](https://github.com/ratspeak/ratdeck)** — original firmware
- **[microReticulum](https://github.com/attermann/microReticulum)** — ESP32 Reticulum stack
- **[Reticulum](https://reticulum.network/)** — the network stack
- **[Sideband](https://github.com/markqvist/Sideband)** — Android/Desktop LXMF client

## License

[GPL-3.0](LICENSE)
