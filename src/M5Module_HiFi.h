/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_HIFI_H
#define M5MODULE_HIFI_H

#include <Arduino.h>
#include <Wire.h>
#include <FS.h>
#include "es8390.hpp"
#include "es8156.hpp"
#include "M5Unified.h"
#include "M5Module_AudioControl.h"

/* Compatibility aliases for the standalone Module-HiFi naming. */
typedef audio_mic_t hifi_mic_t;
typedef audio_hpmode_t hifi_hpmode_t;
typedef audio_hp_mic_t hifi_hp_mic_t;
typedef audio_s1_position_t hifi_s1_position_t;
typedef audio_i2c_bus_t hifi_i2c_bus_t;
#define HIFI_MIC_CLOSE               AUDIO_MIC_CLOSE
#define HIFI_MIC_OPEN                AUDIO_MIC_OPEN
#define HIFI_HPMODE_NATIONAL         AUDIO_HPMODE_NATIONAL
#define HIFI_HPMODE_AMERICAN         AUDIO_HPMODE_AMERICAN
#define HIFI_HP_MIC_OFF              AUDIO_HP_MIC_OFF
#define HIFI_HP_MIC_ON               AUDIO_HP_MIC_ON
#define HIFI_S1_A                    AUDIO_S1_A
#define HIFI_S1_B                    AUDIO_S1_B
#define HIFI_I2C_SYS                 AUDIO_I2C_SYS
#define HIFI_I2C_EXT                 AUDIO_I2C_EXT
#define HIFI_I2C_ADDR                I2C_ADDR
#define HIFI_I2C_ADDR_MIN            I2C_ADDR_MIN
#define HIFI_I2C_ADDR_MAX            I2C_ADDR_MAX
#define HIFI_MICROPHONE_STATUS       MICROPHONE_STATUS
#define HIFI_HEADPHONE_MODE          HEADPHONE_MODE
#define HIFI_HEADPHONE_MIC_STATUS    HEADPHONE_MIC_STATUS
#define HIFI_HEADPHONE_INSERT_STATUS HEADPHONE_INSERT_STATUS
#define HIFI_RGB_LED_BRIGHTNESS      RGB_LED_BRIGHTNESS
#define HIFI_RGB_LED                 RGB_LED
#define HIFI_FLASH_WRITE             FLASH_WRITE
#define HIFI_FIRMWARE_VERSION        FIRMWARE_VERSION
#define HIFI_I2C_ADDRESS             I2C_ADDRESS
#define HIFI_FIRMWARE_VERSION_V10    FIRMWARE_VERSION_V10
#define HIFI_FIRMWARE_VERSION_V11    FIRMWARE_VERSION_V11

typedef enum {
    HIFI_SAMPLE_RATE_8K  = 8000,
    HIFI_SAMPLE_RATE_16K = 16000,
    HIFI_SAMPLE_RATE_44K = 44100,
    HIFI_SAMPLE_RATE_48K = 48000
} hifi_sample_rate_t;

/**
 * @brief Class to manage M5Stack Module Hi-Fi V0.5.
 *
 * Module Hi-Fi uses an ES8156 DAC (0x08) and an ES8390 ADC (0x11) behind an
 * isolated I2S/I2C barrier, plus the same STM32G030F6P6 control expander
 * (0x33) as Module-Audio v1.1. Shared expander control is provided by
 * M5ModuleAudioControl.
 */
class M5ModuleHiFi : public M5ModuleAudioControl {
public:
#if USE_NEW_I2S_API
    M5ModuleHiFi();
#else
    M5ModuleHiFi(i2s_port_t i2s_num = I2S_NUM_0);
#endif
    ~M5ModuleHiFi() override;

    /**
     * @brief Initialize with the board's M-BUS pins.
     *
     * @param i2c I2C bus to use (for example M5.In_I2C or M5.Ex_I2C according
     *            to the physical SW2 position).
     * @param s1_position Physical SW1 clock-select position (default AUDIO_S1_A).
     * @param addr Expander I2C address (default 0x33).
     * @param speed I2C clock speed in Hz (default 400000).
     * @param sample_rate 8000, 16000, 44100 or 48000 Hz (default 16000).
     * @return bool True if the expander and both codecs initialized.
     */
    bool begin(m5::I2C_Class& i2c, audio_s1_position_t s1_position = AUDIO_S1_A, uint8_t addr = I2C_ADDR,
               uint32_t speed = 400000, int sample_rate = 16000);

    /**
     * @brief Sets the speaker volume through the ES8156 DAC.
     *
     * @param volume Volume level (0-100).
     * @return bool True if volume was set successfully, false if the operation failed.
     */
    bool setSpeakerVolume(int volume);

    /**
     * @brief Gets the ES8156 DAC volume level.
     *
     * @return uint8_t Volume level (0-100).
     */
    uint8_t getSpeakerVolume();

    /**
     * @brief Mutes or unmutes the ES8156 DAC.
     *
     * @param mute Set true to mute, false to unmute.
     * @return bool True if the mute state was set successfully, false if the operation failed.
     */
    bool setMute(bool mute);

    /**
     * @brief Sets the ES8390 analog microphone PGA gain.
     *
     * The gain is rounded to the nearest supported step: 0, 3.5, 6.5, 9.5,
     * 12.5, 15.5, 18.5, 21.5, 24.5, 27.5, 30.5 or 33.5 dB.
     *
     * @param db Gain in dB.
     * @return bool True if gain was set successfully, false if the operation failed.
     */
    bool setMicGain(float db);

    /**
     * @brief Gets the configured ES8390 analog microphone gain.
     *
     * @return float Gain in dB.
     */
    float getMicGain();

    /**
     * @brief Sets the ES8390 ADC digital volume.
     *
     * @param volume Volume level (0-100).
     * @return bool True if volume was set successfully, false if the operation failed.
     */
    bool setMicAdcVolume(uint8_t volume);

    /**
     * @brief Gets the ES8390 ADC digital volume.
     *
     * @return uint8_t Volume level (0-100).
     */
    uint8_t getMicAdcVolume();

    /**
     * @brief Configures the I2S driver and both codecs for a sample rate.
     *
     * @param rate 8000, 16000, 44100 or 48000 Hz.
     * @return bool True if the setting was applied successfully, false otherwise.
     */
    bool setSampleRate(hifi_sample_rate_t rate);

    /**
     * @brief Gets the configured sample rate in Hz.
     */
    int getSampleRate() const;

    /**
     * @brief Calculates the buffer size needed for a recording of the specified duration.
     *
     * @param duration Recording duration in seconds.
     * @param sample_rate Sampling rate in Hz (defaults to 0, using the configured rate).
     * @return int Buffer size in bytes required for the recording.
     */
    int getBufferSize(int duration, int sample_rate = 0);

    /**
     * @brief Determines the duration of a recording for a specified buffer size.
     *
     * @param size Buffer size in bytes.
     * @param sample_rate Sampling rate in Hz (defaults to 0, using the configured rate).
     * @return int Duration in seconds of the recording.
     */
    int getDuration(int size, int sample_rate = 0);

    /**
     * @brief Records audio to a file.
     *
     * @param fs Reference to the filesystem to use.
     * @param filename Name of the file to save the recording to.
     * @param size Buffer size in bytes (should be pre-calculated using getBufferSize()).
     * @return bool True if the recording was successful, false if it failed.
     */
    bool record(FS& fs, const char* filename, int size);

    /**
     * @brief Records audio to a buffer.
     *
     * @param buffer Pointer to the buffer where audio data will be stored.
     * @param size Buffer size in bytes (should be pre-calculated using getBufferSize()).
     * @return bool True if the recording was successful, false if it failed.
     */
    bool record(uint8_t* buffer, int size);

    /**
     * @brief Plays audio from a file.
     *
     * @param fs Reference to the filesystem from which to play the audio.
     * @param filename Name of the file containing the audio to play.
     * @return bool True if playback was successful, false if it failed.
     */
    bool play(FS& fs, const char* filename);

    /**
     * @brief Plays audio from a buffer.
     *
     * @param buffer Pointer to the audio buffer.
     * @param size Size of the audio buffer in bytes.
     * @return bool True if playback was successful, false if it failed.
     */
    bool play(const uint8_t* buffer, int size);

protected:
    bool isReservedI2CAddress(uint8_t addr) const override;

private:
    ES8156* _dac = nullptr;
    ES8390* _adc = nullptr;

    float _mic_gain_db  = 18.0f;
    uint8_t _adc_volume = 100;
    int _sample_rate_hz = 16000;
    bool _adc_dirty     = false;

#if USE_NEW_I2S_API
    I2SClass I2S;
#else
    i2s_port_t i2s_num;
    i2s_config_t i2s_cfg;
    i2s_pin_config_t i2s_pin_cfg;
#endif
    bool _i2s_initialized = false;
    int _i2s_mck          = -1;
    int _i2s_bck          = -1;
    int _i2s_ws           = -1;
    int _i2s_do           = -1;
    int _i2s_di           = -1;

    bool codecInit(uint32_t sample_rate);
    bool resetAdc(uint32_t sample_rate);
    bool ensureAdcReady();
    bool i2sDriverInit(int sample_rate);
};

#endif  // M5MODULE_HIFI_H
