/*
 * SPDX-FileCopyrightText: 2024 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_AUDIO_CONTROL_H
#define M5MODULE_AUDIO_CONTROL_H

#include <Arduino.h>
#include "M5Unified.h"

#ifdef ESP_IDF_VERSION
#if (ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0))
#ifndef USE_NEW_I2S_API
#define USE_NEW_I2S_API 1
#endif
#include <ESP_I2S.h>
#else
#ifndef USE_NEW_I2S_API
#define USE_NEW_I2S_API 0
#endif
#include "driver/i2s.h"
#endif
#else
#ifndef USE_NEW_I2S_API
#define USE_NEW_I2S_API 0
#endif
#endif

#define I2C_ADDR                (0x33)
#define I2C_ADDR_MIN            (0x08)
#define I2C_ADDR_MAX            (0x77)
#define MICROPHONE_STATUS       (0x00)
#define HEADPHONE_MODE          (0x10)
#define HEADPHONE_MIC_STATUS    (0x11)
#define HEADPHONE_INSERT_STATUS (0x20)
#define RGB_LED_BRIGHTNESS      (0x30)
#define RGB_LED                 (0x40)
#define FLASH_WRITE             (0xF0)
#define FIRMWARE_VERSION        (0xFE)
#define I2C_ADDRESS             (0xFF)

#define FIRMWARE_VERSION_V10 (0x01)  // Module-Audio v1.0 internal firmware
#define FIRMWARE_VERSION_V11 (0x02)  // Module-Audio v1.1 / Module-HiFi firmware

/**
 * @enum audio_mic_t
 * @brief Microphone/LINE input configuration options
 * @details Corresponds to register 0x00 (R/W)
 *
 * @var AUDIO_MIC_CLOSE
 * Disable MIC/LINE input (value: 0)
 * @var AUDIO_MIC_OPEN
 * Enable MIC/LINE input (value: 1, default)
 */
typedef enum { AUDIO_MIC_CLOSE = 0, AUDIO_MIC_OPEN } audio_mic_t;

/**
 * @enum audio_hpmode_t
 * @brief Headphone output mode configuration options
 * @details Corresponds to register 0x10 (R/W). The values map directly to the
 *          raw register value.
 *
 * Firmware versions describe the two values with different
 * National/American/OMTP/CTIA names (v1.0 calls 0 National/OMTP and 1
 * American/CTIA; v1.1 reverses the labels), while the PA2 level and the U6
 * routing stay identical. Select the value that matches the headset in use
 * instead of relying on the firmware labels.
 *
 * @var AUDIO_HPMODE_0
 * Register value 0 (default)
 * @var AUDIO_HPMODE_1
 * Register value 1
 */
typedef enum { AUDIO_HPMODE_0 = 0, AUDIO_HPMODE_1 } audio_hpmode_t;

/**
 * @enum audio_hp_mic_t
 * @brief Headset microphone path configuration options
 * @details Corresponds to register 0x11 (R/W), firmware 0x02 and later
 *
 * @var AUDIO_HP_MIC_OFF
 * Disable the headset microphone path (value: 0, power-on default)
 * @var AUDIO_HP_MIC_ON
 * Enable the headset microphone path (value: 1)
 */
typedef enum { AUDIO_HP_MIC_OFF = 0, AUDIO_HP_MIC_ON } audio_hp_mic_t;

/**
 * @enum audio_s1_position_t
 * @brief Clock-select switch position (Module-Audio S1 / Module-HiFi SW1)
 * @details The switch swaps the M-BUS MCLK and BCLK/SCLK lines. It is a
 *          mechanical switch with no readback, so the selected value must
 *          match the physical switch position.
 *
 * @var AUDIO_S1_A
 * Position A: MCLK = M-BUS pin 24, BCLK/SCLK = M-BUS pin 22 (value: 0)
 * @var AUDIO_S1_B
 * Position B: MCLK = M-BUS pin 22, BCLK/SCLK = M-BUS pin 24 (value: 1)
 */
typedef enum { AUDIO_S1_A = 0, AUDIO_S1_B } audio_s1_position_t;

/**
 * @enum audio_i2c_bus_t
 * @brief I2C bus selection switch position (Module-HiFi SW2)
 * @details SW2 selects SYS I2C (M-BUS pins 17/18) or EXT I2C (pins 19/20).
 */
typedef enum { AUDIO_I2C_SYS = 0, AUDIO_I2C_EXT } audio_i2c_bus_t;

/**
 * @brief Shared control layer for the Module-Audio series expander.
 *
 * Handles the STM32G030F6P6 control expander (register 0x33 on the M-BUS I2C
 * bus): LINE/MIC switch, headphone mode, headset microphone relay, insertion
 * detection, RGB LEDs, firmware version and I2C address.
 */
class M5ModuleAudioControl {
public:
    virtual ~M5ModuleAudioControl() = default;

    /**
     * @brief Set microphone/LINE input status
     * @param status Audio input state (AUDIO_MIC_CLOSE/AUDIO_MIC_OPEN)
     * @note Controls register 0x00 (R/W)
     * @see audio_mic_t
     */
    void setMICStatus(audio_mic_t status);

    /**
     * @brief Set headphone output mode raw value
     * @param mode Headphone mode register value (AUDIO_HPMODE_0/AUDIO_HPMODE_1)
     * @note Controls register 0x10 (R/W). Firmware versions label the two
     *       values differently; see audio_hpmode_t.
     * @see audio_hpmode_t
     */
    void setHPMode(audio_hpmode_t mode);

    /**
     * @brief Set the headset microphone relay state directly
     * @param status Relay state (AUDIO_HP_MIC_OFF/AUDIO_HP_MIC_ON)
     * @note Controls register 0x11 (R/W), firmware 0x02 and later.
     *       This does not modify the LINE/MIC switch (register 0x00).
     * @see audio_hp_mic_t
     */
    void setHPMICStatus(audio_hp_mic_t status);

    /**
     * @brief Enable or disable the headset microphone path
     *
     * On firmware 0x02 and later this closes the LINE/MIC switch (register
     * 0x00) before enabling the relay (register 0x11), and restores the
     * previous LINE/MIC state when disabled, so both inputs are never
     * selected at the same time. On firmware 0x01 only the shared MIC/LINE
     * switch is available.
     *
     * @param enable True to route the headset microphone, false to restore LINE/MIC.
     * @note Confirm headphone insertion with getHPInsertStatus() first.
     */
    void setHPMic(bool enable);

    /**
     * @brief Set global brightness for all RGB LEDs
     * @param brightness Brightness value (0-100)
     * @note Writes to register 0x30 (R/W), default:10
     */
    void setRGBBrightness(uint8_t brightness);

    /**
     * @brief Set color for specific RGB LED
     * @param num LED number (0-2)
     * @param color 24-bit color value (0xRRGGBB)
     * @note Writes to register 0x40 (R/W). Color components are automatically
     *       decomposed into 3 bytes (R, G, B)
     */
    void setRGBLED(uint8_t num, uint32_t color);

    /**
     * @brief Trigger configuration save to internal Flash
     * @note Writes 1 to register 0xF0 (Write-Only). Requires 20ms for Flash erase.
     * @warning Avoid frequent writes to extend Flash lifespan
     */
    void setFlashWriteBack();

    /**
     * @brief Set device I2C address
     * @param newAddr New I2C address (0x08-0x77, excluding addresses reserved by codecs)
     * @return The current address; out-of-range or reserved values are ignored
     * @note Writes to register 0xFF (R/W). Requires reboot to take effect.
     */
    uint8_t setI2CAddress(uint8_t newAddr);

    /**
     * @brief Get current microphone/LINE input status
     * @return Current audio input state
     * @note Reads from register 0x00 (R/W)
     */
    audio_mic_t getMICStatus();

    /**
     * @brief Get current headphone output mode raw value
     * @return Current headphone mode register value (AUDIO_HPMODE_0/AUDIO_HPMODE_1)
     * @note Reads from register 0x10 (R/W)
     */
    audio_hpmode_t getHPMode();

    /**
     * @brief Get headphone insertion status
     * @return 0=Not inserted, 1=Inserted
     * @note Reads from register 0x20 (Read-Only)
     */
    uint8_t getHPInsertStatus();

    /**
     * @brief Get the headset microphone relay state
     * @return AUDIO_HP_MIC_OFF/AUDIO_HP_MIC_ON
     * @note Reads from register 0x11 (R/W), firmware 0x02 and later.
     */
    audio_hp_mic_t getHPMICStatus();

    /**
     * @brief Get the headset microphone path state
     * @return True when the headset microphone path is enabled
     * @note On firmware 0x01 this reports the shared MIC/LINE state.
     */
    bool getHPMic();

    /**
     * @brief Get current RGB brightness value
     * @return Brightness level (0-100)
     * @note Reads from register 0x30 (R/W)
     */
    uint8_t getRGBBrightness();

    /**
     * @brief Get current color for specific RGB LED
     * @param num LED number (0-2)
     * @return 24-bit color value (0xRRGGBB)
     * @note Reads from register 0x40 (R/W). Combines 3 bytes (R, G, B) into color
     */
    uint32_t getRGBLED(uint8_t num);

    /**
     * @brief Get the internal expander firmware version
     * @return Version code: 0x01 = v1.0 firmware, 0x02 = v1.1 / Hi-Fi firmware
     * @note Reads from register 0xFE (Read-Only). Firmware 0x02 and later
     *       adds the headset microphone relay on register 0x11.
     */
    uint8_t getFirmwareVersion();

    /**
     * @brief Get current I2C device address
     * @return Current I2C address
     * @note Reads from register 0xFF (R/W). Default:0x33
     */
    uint8_t getI2CAddress();

protected:
    M5ModuleAudioControl();

    /**
     * @brief Initialize the control expander on an M5Unified I2C bus.
     *
     * The bus pins must already be configured (for example by M5.begin() for
     * M5.In_I2C / M5.Ex_I2C, or via m5::I2C_Class::begin()).
     *
     * @param i2c Reference to the I2C bus instance to use.
     * @param addr Expander I2C address.
     * @param speed I2C clock speed in Hz.
     * @param attempts Number of firmware-version read attempts (isolated
     *                 modules may answer late after power-up).
     * @param retryDelayMs Delay between attempts in milliseconds.
     * @return bool True if the expander responded and was configured.
     */
    bool beginExpander(m5::I2C_Class& i2c, uint8_t addr, uint32_t speed, uint8_t attempts = 1,
                       uint32_t retryDelayMs = 0);

    /**
     * @brief Writes multiple bytes to a register of an I2C device.
     * @return bool True if the I2C transaction was acknowledged.
     */
    bool writeBytes(uint8_t addr, uint8_t reg, const uint8_t* buffer, uint8_t length);

    /**
     * @brief Reads multiple bytes from a register of an I2C device.
     * @return bool True if all requested bytes were received.
     */
    bool readBytes(uint8_t addr, uint8_t reg, uint8_t* buffer, uint8_t length);

    /**
     * @brief Whether an address is reserved by a codec on this module.
     */
    virtual bool isReservedI2CAddress(uint8_t addr) const;

    m5::I2C_Class* _i2c = nullptr;
    uint32_t _i2c_speed = 400000;
    uint8_t _addr;
    uint8_t _fw_version;
    audio_mic_t _line_mic_status;
};

#endif  // M5MODULE_AUDIO_CONTROL_H
