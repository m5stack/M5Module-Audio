/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 *
 * @Hardwares: M5Core/M5Core2/M5CoreS3 + Module Audio / Module Audio v1.1 / Module Hi-Fi
 * @Dependent Library:
 * M5Unified: https://github.com/m5stack/M5Unified
 * Module Audio: https://github.com/m5stack/M5Module-Audio
 *
 * @Note: Auto-detects Module-Audio (v1.0/v1.1) and Module-HiFi, then plays a
 *        10-second 1 kHz tone through the selected module. Uncomment USE_S1_POSITION_B / USE_HIFI_I2C_EXT at the top
 * of this sketch to match your hardware.
 */

#include <math.h>
#include "M5Unified.h"
#include "M5Module_AudioSeries.h"

// Uncomment to match the physical switches on your module.
// #define USE_S1_POSITION_B
// #define USE_HIFI_I2C_EXT

#ifdef USE_S1_POSITION_B
constexpr audio_s1_position_t kS1Position = AUDIO_S1_B;  // Module-Audio S1 / Module-HiFi SW1
#else
constexpr audio_s1_position_t kS1Position = AUDIO_S1_A;
#endif

#ifdef USE_HIFI_I2C_EXT
constexpr audio_i2c_bus_t kHiFiI2cBus = AUDIO_I2C_EXT;  // Module-HiFi SW2
#else
constexpr audio_i2c_bus_t kHiFiI2cBus = AUDIO_I2C_SYS;
#endif

M5ModuleAudioSeries device;

// One second of 16-bit stereo audio at 16 kHz, played 10 times = 10 seconds.
static int16_t tone_buf[16000 * 2];
static constexpr int kPlaySeconds = 10;

static void showStatus(const char* line1, const char* line2, uint16_t color)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(10, 10);
    M5.Display.println("Tone Test");
    M5.Display.setTextColor(color);
    M5.Display.println(line1);
    M5.Display.setTextColor(TFT_LIGHTGREY);
    M5.Display.setTextSize(1);
    M5.Display.println(line2);
}

void setup()
{
    delay(1000);
    auto cfg            = M5.config();
    cfg.serial_baudrate = 115200;
    M5.begin(cfg);

    Serial.println();
    Serial.println("[BOOT] M5Module-Audio tone test starting ...");
    M5.Display.fillScreen(TFT_BLACK);

    if (!device.begin(kS1Position, kHiFiI2cBus)) {
        showStatus("Module not found", "Module-Audio / Module-HiFi not found", TFT_RED);
        Serial.println("Module-Audio / Module-HiFi not found");
        while (1) {
            delay(1000);
        }
    }

    uint8_t fw = device.getFirmwareVersion();
    if (device.isAudio()) {
        Serial.printf("Detected Module-Audio, firmware: 0x%02X%s\n", fw,
                      fw < FIRMWARE_VERSION_V11 ? " (v1.0)" : " (v1.1)");
        auto& audio = device.audio();
        audio.setSpeakerOutput(DAC_OUTPUT_OUT1);
        audio.setBitsSample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS);
        audio.setSampleRate(SAMPLE_RATE_16K);
    } else {
        Serial.printf("Detected Module-HiFi, expander firmware: 0x%02X\n", fw);
    }

    const float kTwoPi       = 6.2831853f;
    const int16_t kAmplitude = 8000;
    for (size_t i = 0; i < sizeof(tone_buf) / sizeof(tone_buf[0]) / 2; ++i) {
        int16_t sample      = static_cast<int16_t>(kAmplitude * sinf(kTwoPi * 1000.0f * i / 16000.0f));
        tone_buf[i * 2]     = sample;
        tone_buf[i * 2 + 1] = sample;
    }

    device.setSpeakerVolume(30);
    Serial.printf("[OK] Playing 1 kHz tone for %d seconds (Headphone 16kHz/16bit)\n", kPlaySeconds);
    showStatus("Playing 1kHz tone",
               device.isAudio() ? "Module-Audio: 10s tone -> Headphone 16kHz/16bit"
                                : "Module-HiFi: 10s tone -> Headphone 16kHz/16bit",
               TFT_GREEN);
    for (int s = 1; s <= kPlaySeconds; ++s) {
        device.play(reinterpret_cast<const uint8_t*>(tone_buf), sizeof(tone_buf));
        Serial.printf("[PLAY] %d/%d s\n", s, kPlaySeconds);
    }
    Serial.println("Tone played");
    showStatus("Tone played",
               device.isAudio() ? "Module-Audio: 10s tone -> Headphone 16kHz/16bit"
                                : "Module-HiFi: 10s tone -> Headphone 16kHz/16bit",
               TFT_GREEN);
}

void loop()
{
    delay(1000);
}
