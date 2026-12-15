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
 * @Note: Requires a TRRS headset with a microphone. On Module-Audio v1.1
 *        (firmware 0x02 or later) the headset microphone relay is controlled
 *        through register 0x11; v1.0 (firmware 0x01) uses the always-on path
 *        and the shared MIC/LINE switch.
 *        On CoreS3, set MODULE_AUDIO_S1_POSITION to match the physical S1
 *        switch (AUDIO_S1_A or AUDIO_S1_B).
 * @Note: Press button A on Core/Core2, or tap the screen on Core2/CoreS3, to
 *        record one second from the headset microphone and play it back
 *        through the speaker.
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

// One second of 16-bit stereo audio at 8 kHz.
static uint8_t audio_buf[8000 * 2 * 2];

static bool recordTriggered()
{
    // Core/Core2 have button A; Core2/CoreS3 also have a touchscreen.
    if (M5.BtnA.wasClicked()) {
        return true;
    }
    if (M5.Touch.getCount() == 0) {
        return false;
    }
    const auto& touch = M5.Touch.getDetail(0);
    Serial.printf("touch count=%u pressed=%d clicked=%d\n", M5.Touch.getCount(), touch.wasPressed(),
                  touch.wasClicked());
    return touch.wasPressed() || touch.wasClicked();
}

static TwoWire& audioWire()
{
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    if (M5.getBoard() == m5::board_t::board_M5StackCoreS3) {
        // CoreS3's M-BUS I2C shares GPIO11/12 with the internal I2C bus used
        // by the touch panel. Using Wire (I2C0) here would attach another
        // peripheral to those pins and break touch, so share the internal
        // port (I2C1 / Wire1) instead.
        return Wire1;
    }
#endif
    return Wire;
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

    if (!device.begin(audioWire(), MODULE_AUDIO_S1_POSITION)) {
        showStatus("Module Audio", "not found");
        while (1) {
            Serial.println("Module Audio not found");
            delay(1000);
        }
    }

    uint8_t fw = device.getFirmwareVersion();
    Serial.printf("Expander firmware: 0x%02X\n", fw);
    if (fw < FIRMWARE_VERSION_V11) {
        // v1.0 hardware has no relay: the headset microphone path is always
        // on, and the shared MIC/LINE switch selects it.
        Serial.println("Module-Audio v1.0 (firmware 0x01): using the shared MIC/LINE switch");
    }

    device.setRGBBrightness(100);
    // begin() leaves the PGA at 0 dB; raise it for the headset microphone.
    device.setMicGain(MIC_GAIN_24DB);
    device.setMicAdcVolume(100);
    device.setSpeakerVolume(50);
    device.setSpeakerOutput(DAC_OUTPUT_OUT1);
    device.setBitsSample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS);
    device.setSampleRate(SAMPLE_RATE_8K);

    // Start on the LINE/MIC path; setHPMic() selects the headset microphone on demand.
    device.setHPMic(false);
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

    // Immediate on-screen confirmation that the tap/button was recognized.
    showStatus("Input detected", "checking headset...");
    Serial.println("Input detected");
    delay(150);

    if (!device.getHPInsertStatus()) {
        showStatus("No headset", "detected");
        Serial.println("No headset detected");
        return;
    }

    // Select the headset microphone (v1.1 closes LINE/MIC before enabling the relay).
    device.setHPMic(true);

    showStatus("Recording...");
    Serial.println("Recording...");
    if (!device.record(audio_buf, sizeof(audio_buf))) {
        device.setHPMic(false);
        showStatus("Record failed");
        Serial.println("record failed");
        return;
    }

    // Report the recorded level so microphone gain problems are visible.
    const int16_t* samples = reinterpret_cast<const int16_t*>(audio_buf);
    int32_t peak           = 0;
    for (size_t i = 0; i < sizeof(audio_buf) / sizeof(int16_t); ++i) {
        int32_t v = samples[i];
        if (v < 0) {
            v = -v;
        }
        if (v > peak) {
            peak = v;
        }
    }
    char peak_line[24];
    snprintf(peak_line, sizeof(peak_line), "peak=%ld", static_cast<long>(peak));
    Serial.printf("record peak: %ld\n", static_cast<long>(peak));
    showStatus("Recorded", peak_line);
    delay(200);

    // Switch back to LINE/MIC so the speaker output is not picked up again.
    device.setHPMic(false);

    showStatus("Playing...");
    Serial.println("Playing...");
    if (!device.play(audio_buf, sizeof(audio_buf))) {
        showStatus("Play failed");
        Serial.println("play failed");
        return;
    }

    showStatus("Done", "tap to record again");
}
