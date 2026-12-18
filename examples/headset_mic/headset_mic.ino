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
 * @Note: Auto-detects Module-Audio (v1.0/v1.1) and Module-HiFi on the M-BUS
 *        I2C bus. Module-Audio v1.1 (firmware 0x02) controls the headset
 *        microphone relay through register 0x11; v1.0 (firmware 0x01) uses
 *        the shared MIC/LINE switch.
 * @Note: Uncomment USE_S1_POSITION_B / USE_HIFI_I2C_EXT at the top of this sketch to
 *        match the physical switch positions. Module-HiFi requires 5V on the
 *        M-BUS header.
 * @Note: Press button A on Core/Core2, or tap the screen on Core2/CoreS3, to
 *        record one second from the headset microphone and play it back
 *        through the speaker.
 */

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

// One second of 16-bit stereo audio at 8 kHz.
static uint8_t audio_buf[8000 * 2 * 2];

static bool recordTriggered()
{
    if (M5.BtnA.wasClicked()) {
        return true;
    }
    if (M5.Touch.getCount() == 0) {
        return false;
    }
    const auto& touch = M5.Touch.getDetail(0);
    return touch.wasPressed() || touch.wasClicked();
}

static void showStatus(const char* line1, const char* line2 = nullptr)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(0, 0);
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setTextSize(2);
    M5.Display.println("Headset MIC");
    M5.Display.println();
    M5.Display.println(line1);
    if (line2 != nullptr) {
        M5.Display.println(line2);
    }
}

void setup()
{
    delay(1000);
    auto cfg            = M5.config();
    cfg.serial_baudrate = 115200;
    M5.begin(cfg);

    Serial.printf("Board: %d, touch enabled: %d, display: %dx%d\n", (int)M5.getBoard(), M5.Touch.isEnabled(),
                  M5.Display.width(), M5.Display.height());

    if (!device.begin(kS1Position, kHiFiI2cBus)) {
        showStatus("Audio/Hi-Fi", "not found");
        while (1) {
            Serial.println("Module-Audio / Module-HiFi not found");
            delay(1000);
        }
    }

    uint8_t fw = device.getFirmwareVersion();
    if (device.isAudio()) {
        Serial.printf("Detected Module-Audio, firmware: 0x%02X\n", fw);
        if (fw < FIRMWARE_VERSION_V11) {
            Serial.println("Module-Audio v1.0 (firmware 0x01): using the shared MIC/LINE switch");
        }
    } else {
        Serial.printf("Detected Module-HiFi, expander firmware: 0x%02X\n", fw);
    }

    device.setRGBBrightness(100);
    device.setHPMode(AUDIO_HPMODE_NATIONAL);
    device.setSpeakerVolume(50);
    device.setHPMic(false);

    if (device.isAudio()) {
        auto& audio = device.audio();
        // begin() leaves the PGA at 0 dB; raise it for the headset microphone.
        audio.setMicGain(MIC_GAIN_24DB);
        audio.setMicAdcVolume(100);
        audio.setSpeakerOutput(DAC_OUTPUT_OUT1);
        audio.setBitsSample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS);
        audio.setSampleRate(SAMPLE_RATE_8K);
    } else {
        auto& hifi = device.hifi();
        hifi.setMicGain(30.5f);
        hifi.setMicAdcVolume(100);
        hifi.setSampleRate(HIFI_SAMPLE_RATE_8K);
    }

    showStatus("Tap screen or BtnA", "to record 1s");
    Serial.println("Press button A or tap the screen to record from the headset microphone");
}

void loop()
{
    M5.update();
    if (!recordTriggered()) {
        delay(10);
        return;
    }

    showStatus("Input detected", "checking headset...");
    Serial.println("Input detected");
    delay(150);

    if (!device.getHPInsertStatus()) {
        showStatus("No headset", "detected");
        Serial.println("No headset detected");
        return;
    }

    device.setHPMic(true);

    showStatus("Recording...");
    Serial.println("Recording...");
    if (!device.record(audio_buf, sizeof(audio_buf))) {
        device.setHPMic(false);
        showStatus("Record failed");
        Serial.println("record failed");
        return;
    }

    // Switch back to LINE/MIC so the speaker output is not picked up again.
    device.setHPMic(false);

    int16_t* samples = reinterpret_cast<int16_t*>(audio_buf);
    int32_t peak     = 0;
    for (size_t i = 0; i + 1 < sizeof(audio_buf) / sizeof(int16_t); i += 2) {
        int32_t v = samples[i];
        if (v < 0) {
            v = -v;
        }
        if (v > peak) {
            peak = v;
        }
        if (device.isHiFi()) {
            // The Hi-Fi headset microphone only reaches the left ADC channel.
            samples[i + 1] = samples[i];
        }
    }
    char peak_line[24];
    snprintf(peak_line, sizeof(peak_line), "peak=%ld", static_cast<long>(peak));
    Serial.printf("record peak: %ld\n", static_cast<long>(peak));
    showStatus("Recorded", peak_line);
    delay(200);

    showStatus("Playing...");
    Serial.println("Playing...");
    if (!device.play(audio_buf, sizeof(audio_buf))) {
        showStatus("Play failed");
        Serial.println("play failed");
        return;
    }

    showStatus("Done", "tap to record again");
}
