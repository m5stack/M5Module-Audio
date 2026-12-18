# Module-Audio

## Overview

This repository is the Arduino library for the M5Stack Module-Audio series, supporting both **Module-Audio** (v1.0, SKU: M144) and **Module-Audio v1.1** (SKU: M144-V11).

Module-Audio is an audio input/output expansion module with an STM32G030F6P6 microcontroller and an ES8388 audio codec. It provides two 3.5 mm audio jacks: J1 for LINE/MIC input and J2 for stereo headset connection with insertion detection. The module supports CTIA/OMTP headset wiring switching, three WS2812C RGB LEDs, and an onboard I2S pin switch, and stacks with hosts via M5-Bus. It is suitable for applications such as smart voice, interactive art, educational entertainment, and portable recording.

Module-Audio v1.1 supports stereo LINE/MIC recording on J1, provides independent control of the headset microphone channel (register `0x11`), and uses an independent audio LDO.

## Supported Modules

| Module            | SKU      | Expander firmware | Audio codec         | Key differences                                                                         |
| ----------------- | -------- | ----------------- | ------------------- | --------------------------------------------------------------------------------------- |
| Module-Audio      | M144     | 0x01              | ES8388 @ I2C `0x10` | Mono LINE/MIC recording; no independent headset microphone control                      |
| Module-Audio v1.1 | M144-V11 | 0x02              | ES8388 @ I2C `0x10` | Stereo LINE/MIC recording; independent headset microphone switch; independent audio LDO |

The control expander for both modules is the STM32G030F6P6 at I2C address `0x33`.

## Examples

- `headset_mic`: record from the headset microphone and play back.
- `i2sloopback`: continuously record and play a small buffer.
- `player_sd`: play `/hello.wav` from an SD card.
- `player_spiffs`: play `/hello.wav` from SPIFFS.
- `tone`: play a one-second 1 kHz tone.

## Software

- [Module Audio Arduino Quick Start](https://docs.m5stack.com/en/arduino/projects/module/module_audio)
- [Module Audio Arduino Library](https://github.com/m5stack/M5Module-Audio)
- [Module Audio Internal Firmware](https://github.com/m5stack/M5Module-Audio-Internal-FW)
- [Module Audio v1.1 Internal Firmware](https://github.com/m5stack/M5Module-Audio-v1.1-Internal-FW)

## Related Link

- [Module-Audio Documentation](https://docs.m5stack.com/en/module/Module_Audio)
- [Module-Audio v1.1 Documentation](https://docs.m5stack.com/en/module/Module_Audio_v1.1)

## License

- [MIT](https://github.com/m5stack/Module-Audio/blob/main/LICENSE)