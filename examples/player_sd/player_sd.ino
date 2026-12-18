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
 * @Note: Please place hello.wav in the root directory of the SD card.
 */

#include "M5Unified.h"
#include "M5Module_AudioSeries.h"
#include <SPI.h>
#include <SD.h>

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

static void showStatus(const char* line1, const char* line2, uint16_t color)
{
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(10, 10);
    M5.Display.println("SD Player");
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
    Serial.println("[BOOT] M5Module-Audio SD player starting ...");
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
    device.setMicAdcVolume(100);
    device.setSpeakerVolume(40);

    if (device.isAudio()) {
        auto& audio = device.audio();
        Serial.printf("getHPMode:%d\n", audio.getHPMode());
        Serial.printf("getMICStatus:%d\n", audio.getMICStatus());
        Serial.println("Read Reg ES8388 :");
        audio.setSpeakerOutput(DAC_OUTPUT_OUT1);
        audio.setBitsSample(ES_MODULE_ADC, BIT_LENGTH_16BITS);
        audio.setSampleRate(SAMPLE_RATE_44K);
        uint8_t* reg = audio.readAllReg();
        if (reg != nullptr) {
            for (uint8_t i = 0; i < 53; i++) {
                Serial.printf("Reg-%02d = 0x%02x\r\n", i, reg[i]);
            }
        }
    } else {
        auto& hifi = device.hifi();
        Serial.printf("getHPMode:%d\n", hifi.getHPMode());
        Serial.printf("getMICStatus:%d\n", hifi.getMICStatus());
        hifi.setSampleRate(HIFI_SAMPLE_RATE_44K);
    }

    // The SPI_CS pin on the M5Core, M5Core2, and M5CoreS3 is GPIO4
    if (SD.begin(GPIO_NUM_4)) {
        Serial.println("SD card initialized successfully");
    } else {
        showStatus("SD init failed", "Check the SD card and try again", TFT_RED);
        while (1) {
            Serial.println("Failed to initialize SD card. Please check the SD card and try again.");
            delay(1000);
        }
    }

    Serial.println("[OK] Playing /hello.wav (SD -> Headphone 44kHz/16bit)");
    showStatus(
        "Playing /hello.wav",
        device.isAudio() ? "Module-Audio: SD -> Headphone 44kHz/16bit" : "Module-HiFi: SD -> Headphone 44kHz/16bit",
        TFT_GREEN);
}

void loop()
{
    device.play(SD, "/hello.wav");
}
