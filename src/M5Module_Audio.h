/*
 * SPDX-FileCopyrightText: 2024 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_AUDIO_H
#define M5MODULE_AUDIO_H

#include <Arduino.h>
#include <Wire.h>
#include <FS.h>
#include "es8388.hpp"
#include "M5Unified.h"
#include "M5Module_AudioControl.h"

// #define AUDIO_I2C_DEBUG Serial
#if defined AUDIO_I2C_DEBUG
#define serialPrint(...)   AUDIO_I2C_DEBUG.print(__VA_ARGS__)
#define serialPrintln(...) AUDIO_I2C_DEBUG.println(__VA_ARGS__)
#define serialPrintf(...)  AUDIO_I2C_DEBUG.printf(__VA_ARGS__)
#define serialFlush()      AUDIO_I2C_DEBUG.flush()
#else
#endif

/**
 * @brief Class to manage M5ModuleAudio operations including audio input/output and codec control.
 *
 * Shared expander control (headphone mode, headset microphone relay, RGB LEDs,
 * insertion detection) is provided by M5ModuleAudioControl.
 */
class M5ModuleAudio : public M5ModuleAudioControl {
public:
#if USE_NEW_I2S_API
    M5ModuleAudio();
#else
    M5ModuleAudio(i2s_port_t i2s_num = I2S_NUM_0);
#endif
    ~M5ModuleAudio() override;

    /**
     * @brief Initializes with the M-BUS pins for a given S1 switch position.
     *
     * Uses the board's M-BUS pin mapping and swaps MCLK/BCLK according to the
     * physical S1 position. Defaults to position A; pass AUDIO_S1_B when S1
     * is in position B.
     *
     * @param i2c I2C bus to use (for example M5.In_I2C).
     * @param s1_position Physical S1 switch position (AUDIO_S1_A/AUDIO_S1_B).
     * @param addr I2C address of the module (defaults to I2C_ADDR).
     * @param speed I2C clock speed in Hz (defaults to 400000).
     * @return bool True if initialization was successful, false otherwise.
     */
    bool begin(m5::I2C_Class& i2c, audio_s1_position_t s1_position = AUDIO_S1_A, uint8_t addr = I2C_ADDR,
               uint32_t speed = 400000);

    /**
     * @brief Sets the speaker volume.
     *
     * @param volume Volume level (0-100).
     * @return bool True if volume was set successfully, false if the operation failed.
     */
    bool setSpeakerVolume(int volume);

    /**
     * @brief Sets the microphone gain.
     *
     * @param gain Microphone gain level.
     * @return bool True if gain was set successfully, false if the operation failed.
     */
    bool setMicGain(es_mic_gain_t gain);

    /**
     * @brief Selects the ES8388 ADC input source.
     *
     * @param input ADC input routing.
     * @return bool True if the source was set successfully, false otherwise.
     */
    bool setMicInputLine(es_adc_input_t input);

    /**
     * @brief Sets the microphone PGA gain.
     *
     * @param gain PGA gain value.
     * @return bool True if PGA gain was set successfully, false if the operation failed.
     */
    bool setMicPGAGain(es_mic_gain_t gain);

    /**
     * @brief Sets the microphone ADC volume.
     *
     * @param volume Volume level (0-100).
     * @return bool True if volume was set successfully, false if the operation failed.
     */
    bool setMicAdcVolume(uint8_t volume);

    /**
     * @brief Mutes or unmutes the speaker.
     *
     * @param mute Set true to mute, false to unmute.
     * @return bool True if the mute state was set successfully, false if the operation failed.
     */
    bool setMute(bool mute);

    /**
     * @brief Selects the ES8388 DAC output path.
     *
     * @param output Output routing mask.
     * @return bool True if the output path was set successfully, false otherwise.
     */
    bool setSpeakerOutput(es_dac_output_t output);

    /**
     * @brief Configures the ES8388 mixer input sources.
     *
     * @param lmixsel Left mixer source.
     * @param rmixsel Right mixer source.
     * @return bool True if the mixer was configured successfully, false otherwise.
     */
    bool setMixSourceSelect(es_mixsel_t lmixsel, es_mixsel_t rmixsel);

    /**
     * @brief Configures ES8388 sample width.
     *
     * @param mode Codec path to configure.
     * @param bits_len Sample bit width.
     * @return bool True if the setting was applied successfully, false otherwise.
     */
    bool setBitsSample(es_module_t mode, es_bits_length_t bits_len);

    /**
     * @brief Configures ES8388 sample rate.
     *
     * @param rate Target sample rate.
     * @return bool True if the setting was applied successfully, false otherwise.
     */
    bool setSampleRate(es_sample_rate_t rate);

    /**
     * @brief Reads back the configured ES8388 microphone gain.
     *
     * @return uint8_t Current microphone gain register value.
     */
    uint8_t getMicGain();

    /**
     * @brief Reads all ES8388 registers.
     *
     * @return uint8_t* Pointer to a 53-byte register snapshot, or nullptr if unavailable.
     */
    uint8_t* readAllReg();

    /**
     * @brief Calculates the buffer size needed for a recording of the specified duration.
     *
     * @param duration Recording duration in seconds.
     * @param sample_rate Sampling rate in Hz (defaults to 0).
     * @return int Buffer size in bytes required for the recording.
     */
    int getBufferSize(int duration, int sample_rate = 0);

    /**
     * @brief Determines the duration of a recording for a specified buffer size.
     *
     * @param size Buffer size in bytes.
     * @param sample_rate Sampling rate in Hz (defaults to 0).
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
    ES8388* es8388;

    // I2S configuration
#if USE_NEW_I2S_API
    I2SClass I2S;
#else
    i2s_port_t i2s_num;
    i2s_config_t i2s_cfg;
    i2s_pin_config_t i2s_pin_cfg;
#endif
    bool _i2s_initialized = false;

    // I2S pin numbers
    int _i2s_mck = -1;
    int _i2s_bck = -1;
    int _i2s_ws  = -1;
    int _i2s_do  = -1;
    int _i2s_di  = -1;

    // Initializes the ES8388 codec
    bool es8388_codec_init();

    // Initializes the I2S driver
    bool i2s_driver_init(int sample_rate);
};

#endif  // M5MODULE_AUDIO_H
