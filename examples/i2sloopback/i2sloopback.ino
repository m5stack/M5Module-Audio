/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 *
 * @Hardwares: M5Core/M5Core2/M5CoreS3 + Module Audio
 * @Dependent Library:
 * M5Unified: https://github.com/m5stack/M5Unified
 * Module Audio: https://github.com/m5stack/M5Module-Audio
 *
 */

#include "M5Unified.h"
#include "M5Module_Audio.h"

// S1 defaults to position A on every host. Build with -DMODULE_AUDIO_S1_B to
// select position B without editing this file.

// #define MODULE_AUDIO_S1_B
#ifndef MODULE_AUDIO_S1_POSITION
#ifdef MODULE_AUDIO_S1_B
#define MODULE_AUDIO_S1_POSITION AUDIO_S1_B
#else
#define MODULE_AUDIO_S1_POSITION AUDIO_S1_A
#endif
#endif

M5ModuleAudio device;

static uint8_t audio_buf[4096];

void setup()
{
    delay(1000);
    auto cfg            = M5.config();
    cfg.serial_baudrate = 115200;
    M5.begin(cfg);

    if (!device.begin(Wire, MODULE_AUDIO_S1_POSITION)) {
        while (1) {
            Serial.println("Module Audio not found");
            delay(1000);
        }
    }
    device.setHPMode(AUDIO_HPMODE_NATIONAL);
    device.setMICStatus(AUDIO_MIC_OPEN);
    device.setRGBBrightness(100);
    Serial.printf("getHPMode:%d\n", device.getHPMode());
    Serial.printf("getMICStatus:%d\n", device.getMICStatus());
    for (int i = 0; i <= 2; i++) {
        device.setRGBLED(i, 0xFFFFFF);
    }
    Serial.println("Read Reg ES8388 :");
    uint8_t *reg = device.readAllReg();
    if (reg != nullptr) {
        for (uint8_t i = 0; i < 53; i++) {
            Serial.printf("Reg-%02d = 0x%02x\r\n", i, reg[i]);
        }
    }
    device.setHPMic(true);
    device.setMicInputLine(ADC_INPUT_LINPUT1_RINPUT1);
    device.setMicGain(MIC_GAIN_12DB);
    device.setMicAdcVolume(80);
    device.setSpeakerVolume(50);
    device.setSpeakerOutput(DAC_OUTPUT_OUT1);
    device.setBitsSample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS);
    device.setSampleRate(SAMPLE_RATE_32K);
}

void loop()
{
    if (!device.record(audio_buf, sizeof(audio_buf))) {
        Serial.println("record failed");
        return;
    }

    if (!device.play(audio_buf, sizeof(audio_buf))) {
        Serial.println("play failed");
        return;
    }
}
