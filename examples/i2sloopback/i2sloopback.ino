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
 *        I2C bus. Module-HiFi requires 5V on the M-BUS header.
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

static uint8_t audio_buf[4096];

static void showStatus(const char* line1, const char* line2, uint16_t color)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(10, 10);
    M5.Display.println("I2S Loopback");
    M5.Display.setTextColor(color);
    M5.Display.println(line1);
    M5.Display.setTextColor(TFT_LIGHTGREY);
    M5.Display.println(line2);
}

void setup()
{
    delay(1000);
    auto cfg            = M5.config();
    cfg.serial_baudrate = 115200;
    M5.begin(cfg);

    Serial.println();
    Serial.println("[BOOT] M5Module-Audio I2S Loopback starting ...");
    M5.Display.fillScreen(TFT_BLACK);

    if (!device.begin(kS1Position, kHiFiI2cBus)) {
        showStatus("Module not found", "Module-Audio / Module-HiFi not found", TFT_RED);
        while (1) {
            Serial.println("Module-Audio / Module-HiFi not found");
            delay(1000);
        }
    }

    uint8_t fw = device.getFirmwareVersion();
    if (device.isAudio()) {
        Serial.printf("Detected Module-Audio, firmware: 0x%02X%s\n", fw,
                      fw < FIRMWARE_VERSION_V11 ? " (v1.0)" : " (v1.1)");
    } else {
        Serial.printf("Detected Module-HiFi, expander firmware: 0x%02X\n", fw);
    }

    device.setHPMode(AUDIO_HPMODE_NATIONAL);
    device.setMICStatus(AUDIO_MIC_OPEN);
    device.setRGBBrightness(100);
    for (int i = 0; i <= 2; i++) {
        device.setRGBLED(i, 0xFFFFFF);
    }
    bool useHeadsetMic = device.getHPInsertStatus() != 0;
    device.setHPMic(useHeadsetMic);
    device.setMicAdcVolume(80);
    device.setSpeakerVolume(50);
    Serial.printf("Headset detected: %d, using %s microphone\n", useHeadsetMic ? 1 : 0,
                  useHeadsetMic ? "headset" : "LINE/MIC");

    if (device.isAudio()) {
        auto& audio = device.audio();
        Serial.printf("getHPMode:%d\n", audio.getHPMode());
        Serial.printf("getMICStatus:%d\n", audio.getMICStatus());
        Serial.println("Read Reg ES8388 :");
        uint8_t* reg = audio.readAllReg();
        if (reg != nullptr) {
            for (uint8_t i = 0; i < 53; i++) {
                Serial.printf("Reg-%02d = 0x%02x\r\n", i, reg[i]);
            }
        }
        audio.setMicInputLine(ADC_INPUT_LINPUT1_RINPUT1);
        audio.setMicGain(MIC_GAIN_12DB);
        audio.setSpeakerOutput(DAC_OUTPUT_OUT1);
        audio.setBitsSample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS);
        audio.setSampleRate(SAMPLE_RATE_32K);
    } else {
        auto& hifi = device.hifi();
        Serial.printf("getHPMode:%d\n", hifi.getHPMode());
        Serial.printf("getMICStatus:%d\n", hifi.getMICStatus());
        hifi.setMicGain(30.5f);
        hifi.setMicAdcVolume(100);
        hifi.setSampleRate(HIFI_SAMPLE_RATE_8K);
    }

    Serial.println("[OK] Loopback running: MIC -> Headphone (real-time)");
    showStatus(
        "Loopback running",
        device.isAudio() ? "Module-Audio: MIC -> Headphone 32kHz/16bit" : "Module-HiFi: MIC -> Headphone 8kHz/16bit",
        TFT_GREEN);
}

void loop()
{
    if (!device.record(audio_buf, sizeof(audio_buf))) {
        Serial.println("record failed");
        delay(100);
        return;
    }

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
    static uint32_t loopCount = 0;
    if ((++loopCount % 8) == 0) {
        Serial.printf("loop %lu record peak: %ld\n", static_cast<unsigned long>(loopCount), static_cast<long>(peak));
    }

    if (!device.play(audio_buf, sizeof(audio_buf))) {
        Serial.println("play failed");
        delay(100);
        return;
    }
}
