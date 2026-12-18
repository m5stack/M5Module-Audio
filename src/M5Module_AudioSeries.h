/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_AUDIOSERIES_H
#define M5MODULE_AUDIOSERIES_H

#include <Arduino.h>
#include <FS.h>
#include "M5Module_Audio.h"
#include "M5Module_HiFi.h"

/**
 * @brief Auto-detects and wraps the Module-Audio series devices.
 *
 * Probes the M-BUS I2C bus at begin: ES8388 (0x10) selects M5ModuleAudio
 * (v1.0/v1.1 are distinguished by the expander firmware version), while
 * ES8156 (0x08) or ES8390 (0x11) selects M5ModuleHiFi. Shared methods
 * forward to the detected device; use audio()/hifi() for model-specific APIs.
 */
class M5ModuleAudioSeries {
public:
    enum class ModuleType : uint8_t {
        None  = 0,
        Audio = 1,
        HiFi  = 2,
    };

    ModuleType kind() const
    {
        return _kind;
    }

    bool isAudio() const
    {
        return _kind == ModuleType::Audio;
    }

    bool isHiFi() const
    {
        return _kind == ModuleType::HiFi;
    }

    M5ModuleAudio& audio()
    {
        return _audio;
    }

    M5ModuleHiFi& hifi()
    {
        return _hifi;
    }

    /**
     * @brief Probe the bus and initialize the detected module.
     *
     * The switch positions have no software readback, so pass the physical
     * positions from the sketch. Module-Audio S1 and Module-HiFi SW1 share
     * the same clock-swap semantics, so one s1_position covers both.
     * Defaults: S1/SW1=A, SW2=SYS.
     */
    bool begin(audio_s1_position_t s1_position = AUDIO_S1_A, audio_i2c_bus_t hifi_i2c_bus = AUDIO_I2C_SYS);

    uint8_t getFirmwareVersion();
    uint8_t getHPInsertStatus();

    void setHPMode(audio_hpmode_t mode);
    void setMICStatus(audio_mic_t status);
    void setHPMic(bool enable);
    void setRGBBrightness(uint8_t brightness);
    void setRGBLED(uint8_t num, uint32_t color);
    void setMicAdcVolume(uint8_t volume);
    void setSpeakerVolume(int volume);

    bool record(uint8_t* buffer, int size);
    bool play(const uint8_t* buffer, int size);
    bool play(FS& fs, const char* filename);

private:
    ModuleType _kind = ModuleType::None;
    M5ModuleAudio _audio;
    M5ModuleHiFi _hifi;
    m5::I2C_Class _custom_i2c;
};

#endif  // M5MODULE_AUDIOSERIES_H
