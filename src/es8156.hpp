/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_HIFI_ES8156_HPP
#define M5MODULE_HIFI_ES8156_HPP

#include <Arduino.h>
#include "M5Unified.h"

#define ES8156_ADDR (0x08)

/* ES8156 register map (page 0). */
#define ES8156_RESET_CONTROL          (0x00)
#define ES8156_MAIN_CLOCK_CONTROL     (0x01)
#define ES8156_MODE_CONFIG            (0x02)
#define ES8156_MASTER_LRCK_DIVIDER_H  (0x03)
#define ES8156_MASTER_LRCK_DIVIDER_L  (0x04)
#define ES8156_MASTER_CLOCK_CONTROL   (0x05)
#define ES8156_NFS_CONFIG             (0x06)
#define ES8156_MISC_CONTROL_1         (0x07)
#define ES8156_CLOCK_OFF              (0x08)
#define ES8156_MISC_CONTROL_2         (0x09)
#define ES8156_TIME_CONTROL_1         (0x0A)
#define ES8156_TIME_CONTROL_2         (0x0B)
#define ES8156_CHIP_STATUS            (0x0C)
#define ES8156_P2S_CONTROL            (0x0D)
#define ES8156_DAC_COUNTER_PARAMETER  (0x10)
#define ES8156_SDP_INTERFACE_CONFIG_1 (0x11)
#define ES8156_AUTOMUTE_CONTROL       (0x12)
#define ES8156_MUTE_CONTROL           (0x13)
#define ES8156_VOLUME_CONTROL         (0x14)
#define ES8156_ALC_CONFIG_1           (0x15)
#define ES8156_ALC_CONFIG_2           (0x16)
#define ES8156_ALC_LEVEL              (0x17)
#define ES8156_MISC_CONTROL_3         (0x18)
#define ES8156_EQ_CONTROL_1           (0x19)
#define ES8156_EQ_CONFIG_2            (0x1A)
#define ES8156_ANALOG_SYSTEM_1        (0x20)
#define ES8156_ANALOG_SYSTEM_2        (0x21)
#define ES8156_ANALOG_SYSTEM_3        (0x22)
#define ES8156_ANALOG_SYSTEM_4        (0x23)
#define ES8156_ANALOG_LOW_POWER       (0x24)
#define ES8156_ANALOG_SYSTEM_5        (0x25)
#define ES8156_EQ_DATA_RAM            (0x40)
#define ES8156_PAGE_SELECT            (0xFC)
#define ES8156_CHIP_ID1               (0xFD)
#define ES8156_CHIP_ID0               (0xFE)
#define ES8156_CHIP_VERSION           (0xFF)

#define ES8156_CHIP_ID (0x8155)

/* RESET_CONTROL bits. */
#define ES8156_CSM_ON    (0x01)
#define ES8156_SEQ_DIS   (0x02)
#define ES8156_RESET_ALL (0x1C)

/* MODE_CONFIG bits. */
#define ES8156_MS_MODE       (0x01)
#define ES8156_SOFT_MODE_SEL (0x04)
#define ES8156_MCLK_SEL      (0x80)

/* SDP_INTERFACE_CONFIG_1 fields. */
#define ES8156_SP_PROTOCOL_MASK    (0x07)
#define ES8156_SP_WORD_LENGTH_MASK (0x70)

class ES8156 {
public:
    enum Format : uint8_t {
        FORMAT_I2S            = 0x00,
        FORMAT_LEFT_JUSTIFIED = 0x01,
        FORMAT_DSP_A          = 0x03,
        FORMAT_DSP_B          = 0x07,
    };

    static constexpr uint32_t MIN_SAMPLE_RATE = 8000;
    static constexpr uint32_t MAX_SAMPLE_RATE = 48000;

    static constexpr uint8_t BITS_16 = 0x30;
    static constexpr uint8_t BITS_20 = 0x10;
    static constexpr uint8_t BITS_24 = 0x00;
    static constexpr uint8_t BITS_32 = 0x40;

    explicit ES8156(m5::I2C_Class* i2c, uint8_t address = ES8156_ADDR, uint32_t speed = 400000);

    bool init(uint32_t sample_rate = 16000);
    bool deinit();
    bool setSampleRate(uint32_t sample_rate);
    bool setFormat(uint8_t format);
    bool setBitsPerSample(uint8_t bits);
    bool setDACVolume(uint8_t volume);
    uint8_t getDACVolume() const;
    bool setMute(bool mute);
    bool isMuted() const;
    bool getChipId(uint16_t& chip_id);
    bool getChipVersion(uint8_t& version);

    bool writeRegister(uint8_t reg, uint8_t data);
    bool readRegister(uint8_t reg, uint8_t& data);

private:
    bool updateBits(uint8_t reg, uint8_t mask, uint8_t value);
    bool reset();
    bool writeVolume(uint8_t volume);

    m5::I2C_Class* _i2c;
    uint8_t _address;
    uint32_t _speed;
    uint8_t _volume = 0;
    bool _muted     = false;
};

#endif  // M5MODULE_HIFI_ES8156_HPP
