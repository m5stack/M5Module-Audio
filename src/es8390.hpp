/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef M5MODULE_HIFI_ES8390_HPP
#define M5MODULE_HIFI_ES8390_HPP

#include <Arduino.h>
#include "M5Unified.h"

#define ES8390_ADDR (0x11)

/* ES8390 register map. Values shared with ES8389 come from the Everest
 * reference driver; do not reuse ES8388/ES8311 register values for this chip. */
#define ES8390_RESET                       (0x00)
#define ES8390_MASTER_MODE                 (0x01)
#define ES8390_MASTER_CLOCK                (0x02)
#define ES8390_CLOCK_OFF1                  (0x03)
#define ES8390_MAIN_CLOCK_DIVIDER1         (0x04)
#define ES8390_MASTER_CLOCK_MULTIPLICATION (0x05)
#define ES8390_MAIN_CLOCK_MUX1             (0x06)
#define ES8390_MAIN_CLOCK_MUX2             (0x07)
#define ES8390_ADC_CLOCK_CONTROL           (0x08)
#define ES8390_DAC_CLOCK_CONTROL1          (0x09)
#define ES8390_DAC_CLOCK_CONTROL2          (0x0A)
#define ES8390_MASTER_SCLK_DIVIDER         (0x0B)
#define ES8390_MASTER_LRCK_DIVIDER1        (0x0C)
#define ES8390_MASTER_LRCK_DIVIDER2        (0x0D)
#define ES8390_CLOCK_OFF2                  (0x0E)
#define ES8390_OSC_CLOCK_CONTROL           (0x0F)
#define ES8390_CSM_JUMP_CONTROL            (0x10)
#define ES8390_MAIN_CLOCK_DIVIDER2         (0x11)
#define ES8390_ADC_SP_CONTROL              (0x20)
#define ES8390_ADC_OSR_CONTROL             (0x21)
#define ES8390_ADC_DSP_COUNTER             (0x22)
#define ES8390_ADC_MODE_CONTROL            (0x23)
#define ES8390_ADC_HPF_CONTROL1            (0x24)
#define ES8390_ADC_HPF_CONTROL2            (0x25)
#define ES8390_ADC_OSR_VOLUME              (0x26)
#define ES8390_ADC1_VOLUME                 (0x27)
#define ES8390_ADC2_VOLUME                 (0x28)
#define ES8390_ALC_CONTROL1                (0x29)
#define ES8390_ADC_PTDM_CONTROL            (0x2A)
#define ES8390_ALC_CONTROL2                (0x2B)
#define ES8390_ALC_CONTROL3                (0x2C)
#define ES8390_ALC_CONTROL4                (0x2D)
#define ES8390_ADC_LRCK_SYNC_CONTROL       (0x2F)
#define ES8390_ADC_RESET_CONTROL           (0x31)
#define ES8390_DAC_SERIAL_PORT             (0x40)
#define ES8390_DAC_DSM_COUNTER             (0x41)
#define ES8390_DAC_DSP_COUNTER             (0x42)
#define ES8390_DAC_MISC_CONTROL1           (0x43)
#define ES8390_DAC_MIX_CONTROL             (0x44)
#define ES8390_DAC_MISC_CONTROL2           (0x45)
#define ES8390_DAC1_VOLUME                 (0x46)
#define ES8390_DAC2_VOLUME                 (0x47)
#define ES8390_MIX_VOLUME                  (0x48)
#define ES8390_DAC_VC_RAMP                 (0x49)
#define ES8390_DAC_RESET                   (0x4D)
#define ES8390_VMID_CONTROL                (0x60)
#define ES8390_ANALOG_ENABLE1              (0x61)
#define ES8390_ANALOG_SYSTEM1              (0x62)
#define ES8390_ANALOG_SYSTEM2              (0x63)
#define ES8390_ADC_ANALOG_ENABLE           (0x64)
#define ES8390_DAC_ANALOG_CONTROL          (0x69)
#define ES8390_ANALOG_LOW_POWER1           (0x6B)
#define ES8390_ANALOG_LOW_POWER2           (0x6C)
#define ES8390_ADC_ANALOG_CONTROL1         (0x6D)
#define ES8390_PGA_ANALOG_CONTROL          (0x6E)
#define ES8390_ADC_ANALOG_CONTROL2         (0x6F)
#define ES8390_ADC_ANALOG_CONTROL3         (0x70)
#define ES8390_ADC_ANALOG_CONTROL4         (0x71)
#define ES8390_PGA1_GAIN                   (0x72)
#define ES8390_PGA2_GAIN                   (0x73)
#define ES8390_CHIP_MISC                   (0xF0)
#define ES8390_CSM_STATE_REPORT            (0xF1)
#define ES8390_PULL_DOWN_CONTROL           (0xF2)
#define ES8390_ISOLATION_CONTROL           (0xF3)
#define ES8390_CSM_STATE_CONTROL           (0xF4)
#define ES8390_CHIP_ID1                    (0xFD)
#define ES8390_CHIP_ID0                    (0xFE)

#define ES8390_CHIP_ID (0x8389)

/* ADC_SP_CONTROL fields. */
#define ES8390_ADC_SP_WL_MASK    (0xE0)
#define ES8390_ADC_SP_PTL_MASK   (0x1C)
#define ES8390_ADC_P2S_MUTE_MASK (0x03)

/* PGA gain control fields. */
#define ES8390_PGA_SE_MODE    (0x40)
#define ES8390_PGA_INPUT_MASK (0x70)
#define ES8390_PGA_GAIN_MASK  (0x0F)

class ES8390 {
public:
    enum Input : uint8_t {
        INPUT_NONE = 0,
        INPUT1     = 1,
        INPUT2     = 2,
        INPUT_BOTH = 3,
    };

    enum Format : uint8_t {
        FORMAT_I2S            = 0x00,
        FORMAT_LEFT_JUSTIFIED = 0x04,
        FORMAT_DSP_A          = 0x08,
        FORMAT_DSP_B          = 0x18,
    };

    static constexpr uint8_t BITS_16 = 0x60;
    static constexpr uint8_t BITS_18 = 0x40;
    static constexpr uint8_t BITS_20 = 0x20;
    static constexpr uint8_t BITS_24 = 0x00;
    static constexpr uint8_t BITS_32 = 0x80;

    explicit ES8390(m5::I2C_Class* i2c, uint8_t address = ES8390_ADDR, uint32_t speed = 400000);

    bool init(uint32_t sample_rate = 16000);
    bool deinit();
    bool setSampleRate(uint32_t sample_rate);
    bool setFormat(uint8_t format);
    bool setBitsPerSample(uint8_t bits);
    bool setInput(Input left, Input right);
    bool setADCVolume(uint8_t volume);
    uint8_t getADCVolume() const;
    bool setMicGain(float db);
    float getMicGain() const;
    bool getChipId(uint16_t& chip_id);

    bool writeRegister(uint8_t reg, uint8_t data);
    bool readRegister(uint8_t reg, uint8_t& data);

private:
    bool baseInit();
    bool standby();
    bool powerUp();
    bool writeClockRegisters(uint32_t sample_rate);
    bool hpfCoefficients(uint32_t sample_rate, uint8_t& hpfl, uint8_t& hpfr) const;
    bool unmute();
    bool updateBits(uint8_t reg, uint8_t mask, uint8_t value);

    m5::I2C_Class* _i2c;
    uint8_t _address;
    uint32_t _speed;
    uint8_t _adc_volume = 0;
    float _mic_gain_db  = 0.0f;
};

#endif  // M5MODULE_HIFI_ES8390_HPP
