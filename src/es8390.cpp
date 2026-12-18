/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "es8390.hpp"
#include <math.h>

namespace {

struct GainStep {
    float db;
    uint8_t code;
};

const GainStep kGainTable[] = {
    {0.0f, 0},  {3.5f, 1},  {6.5f, 2},   {9.5f, 3},   {12.5f, 6},  {15.5f, 7},
    {18.5f, 8}, {21.5f, 9}, {24.5f, 10}, {27.5f, 11}, {30.5f, 12}, {33.5f, 13},
};

const uint8_t kClockRegisters[] = {
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0F, 0x11, 0x21, 0x22,
    0x26, 0x30, 0x41, 0x42, 0x43, 0xF0, 0xF1, 0x16, 0x18, 0x19,
};

const uint8_t kClockValues8k[] = {
    0x01, 0x45, 0x04, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F,
    0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07,
};

const uint8_t kClockValues16k[] = {
    0x00, 0x41, 0x04, 0xC0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F,
    0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E,
};

const uint8_t kClockValues44k48k[] = {
    0x01, 0x41, 0x04, 0xD0, 0x10, 0xC1, 0x80, 0x40, 0x00, 0x1F, 0x7F,
    0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28,
};

const uint16_t kHpfTable[10][10] = {
    {1020, 754, 624, 559, 527, 511, 502, 498, 497, 496},
    {754, 495, 368, 306, 274, 259, 251, 247, 246, 244},
    {624, 368, 243, 182, 151, 136, 128, 124, 123, 121},
    {559, 306, 182, 120, 90, 75, 68, 63, 62, 60},
    {527, 274, 151, 90, 60, 45, 38, 33, 32, 31},
    {511, 259, 136, 75, 45, 30, 23, 19, 18, 17},
    {502, 251, 128, 68, 38, 23, 16, 13, 11, 11},
    {498, 247, 124, 63, 33, 19, 13, 10, 8, 8},
    {497, 246, 123, 62, 32, 18, 11, 8, 8, 0},
    {496, 244, 121, 60, 31, 17, 11, 8, 0, 0},
};

bool isSupportedSampleRate(uint32_t sample_rate)
{
    return sample_rate == 8000 || sample_rate == 16000 || sample_rate == 44100 || sample_rate == 48000;
}

}  // namespace

ES8390::ES8390(m5::I2C_Class* i2c, uint8_t address, uint32_t speed) : _i2c(i2c), _address(address), _speed(speed)
{
}

bool ES8390::init(uint32_t sample_rate)
{
    uint16_t chip_id = 0;
    if (!getChipId(chip_id) || chip_id != ES8390_CHIP_ID) {
        return false;
    }
    if (!isSupportedSampleRate(sample_rate)) {
        return false;
    }

    _mic_gain_db = 0.0f;
    _adc_volume  = 100;

    bool res = true;
    res &= baseInit();
    res &= standby();
    res &= writeClockRegisters(sample_rate);
    res &= powerUp();
    res &= setBitsPerSample(16);
    res &= setFormat(FORMAT_I2S);
    res &= setInput(INPUT1, INPUT1);
    res &= setADCVolume(100);
    res &= unmute();
    return res;
}

bool ES8390::deinit()
{
    return standby();
}

bool ES8390::setSampleRate(uint32_t sample_rate)
{
    return writeClockRegisters(sample_rate);
}

bool ES8390::setFormat(uint8_t format)
{
    if (format != FORMAT_I2S && format != FORMAT_LEFT_JUSTIFIED && format != FORMAT_DSP_A && format != FORMAT_DSP_B) {
        return false;
    }
    return updateBits(ES8390_ADC_SP_CONTROL, ES8390_ADC_SP_PTL_MASK, format);
}

bool ES8390::setBitsPerSample(uint8_t bits)
{
    uint8_t value = 0;
    switch (bits) {
        case 16:
            value = BITS_16;
            break;
        case 18:
            value = BITS_18;
            break;
        case 20:
            value = BITS_20;
            break;
        case 24:
            value = BITS_24;
            break;
        case 32:
            value = BITS_32;
            break;
        default:
            return false;
    }
    return updateBits(ES8390_ADC_SP_CONTROL, ES8390_ADC_SP_WL_MASK, value);
}

bool ES8390::setInput(Input left, Input right)
{
    uint8_t left_value  = static_cast<uint8_t>(left);
    uint8_t right_value = static_cast<uint8_t>(right);
    if (left_value > INPUT_BOTH || right_value > INPUT_BOTH) {
        return false;
    }
    bool res = true;
    res &=
        updateBits(ES8390_PGA1_GAIN, ES8390_PGA_INPUT_MASK, ES8390_PGA_SE_MODE | static_cast<uint8_t>(left_value << 4));
    res &= updateBits(ES8390_PGA2_GAIN, ES8390_PGA_INPUT_MASK,
                      ES8390_PGA_SE_MODE | static_cast<uint8_t>(right_value << 4));
    return res;
}

bool ES8390::setADCVolume(uint8_t volume)
{
    if (volume > 100) volume = 100;
    _adc_volume   = volume;
    uint8_t value = static_cast<uint8_t>((static_cast<uint16_t>(volume) * 0xBF + 50) / 100);
    bool res      = true;
    res &= writeRegister(ES8390_ADC1_VOLUME, value);
    res &= writeRegister(ES8390_ADC2_VOLUME, value);
    return res;
}

uint8_t ES8390::getADCVolume() const
{
    return _adc_volume;
}

bool ES8390::setMicGain(float db)
{
    float best_db     = kGainTable[0].db;
    uint8_t best_code = kGainTable[0].code;
    for (size_t i = 1; i < sizeof(kGainTable) / sizeof(kGainTable[0]); ++i) {
        float item_db = kGainTable[i].db;
        if (fabs(item_db - db) < fabs(best_db - db)) {
            best_db   = item_db;
            best_code = kGainTable[i].code;
        }
    }
    _mic_gain_db = best_db;
    bool res     = true;
    res &= updateBits(ES8390_PGA1_GAIN, ES8390_PGA_GAIN_MASK, best_code);
    res &= updateBits(ES8390_PGA2_GAIN, ES8390_PGA_GAIN_MASK, best_code);
    return res;
}

float ES8390::getMicGain() const
{
    return _mic_gain_db;
}

bool ES8390::getChipId(uint16_t& chip_id)
{
    uint8_t high = 0;
    uint8_t low  = 0;
    if (!readRegister(ES8390_CHIP_ID1, high) || !readRegister(ES8390_CHIP_ID0, low)) {
        return false;
    }
    chip_id = (static_cast<uint16_t>(high) << 8) | low;
    return true;
}

bool ES8390::writeRegister(uint8_t reg, uint8_t data)
{
    return _i2c->writeRegister(_address, reg, &data, 1, _speed);
}

bool ES8390::readRegister(uint8_t reg, uint8_t& data)
{
    return _i2c->readRegister(_address, reg, &data, 1, _speed);
}

bool ES8390::baseInit()
{
    bool res = true;
    // Release the DVDD isolation before touching DVDD registers.
    res &= writeRegister(ES8390_ISOLATION_CONTROL, 0x56);
    res &= writeRegister(ES8390_RESET, 0x7E);
    res &= writeRegister(ES8390_ISOLATION_CONTROL, 0x38);
    res &= writeRegister(ES8390_ADC_HPF_CONTROL1, 0x64);
    res &= writeRegister(ES8390_ADC_HPF_CONTROL2, 0x04);
    res &= writeRegister(ES8390_DAC_MISC_CONTROL2, 0x03);
    res &= writeRegister(ES8390_VMID_CONTROL, 0x2A);
    res &= writeRegister(ES8390_ANALOG_ENABLE1, 0xC9);
    res &= writeRegister(ES8390_ANALOG_SYSTEM1, 0x4F);
    res &= writeRegister(ES8390_ANALOG_SYSTEM2, 0x06);
    res &= writeRegister(ES8390_ANALOG_LOW_POWER1, 0x00);
    res &= writeRegister(ES8390_ADC_ANALOG_CONTROL1, 0x16);
    res &= writeRegister(ES8390_PGA_ANALOG_CONTROL, 0xAA);
    res &= writeRegister(ES8390_ADC_ANALOG_CONTROL2, 0x66);
    res &= writeRegister(ES8390_ADC_ANALOG_CONTROL3, 0x99);
    res &= writeRegister(ES8390_ADC_MODE_CONTROL, 0x00);
    res &= updateBits(ES8390_ADC_ANALOG_CONTROL1, 0xC0, 0x00);
    res &= updateBits(ES8390_ADC_MODE_CONTROL, 0x03, 0x00);
    res &= updateBits(ES8390_PGA1_GAIN, 0x70, 0x10);
    res &= updateBits(ES8390_PGA2_GAIN, 0x70, 0x10);
    res &= writeRegister(ES8390_CSM_JUMP_CONTROL, 0xC4);
    res &= writeRegister(ES8390_MASTER_MODE, 0x08);
    res &= writeRegister(ES8390_CSM_STATE_REPORT, 0x00);

    // Undocumented system registers required by the reference driver.
    res &= writeRegister(0x12, 0x01);
    res &= writeRegister(0x13, 0x01);
    res &= writeRegister(0x14, 0x01);
    res &= writeRegister(0x15, 0x01);
    res &= writeRegister(0x16, 0x35);
    res &= writeRegister(0x17, 0x09);
    res &= writeRegister(0x18, 0x91);
    res &= writeRegister(0x19, 0x28);
    res &= writeRegister(0x1A, 0x01);
    res &= writeRegister(0x1B, 0x01);
    res &= writeRegister(0x1C, 0x11);

    res &= writeRegister(ES8390_CHIP_MISC, 0x13);
    res &= writeRegister(ES8390_MASTER_CLOCK, 0x00);
    res &= writeRegister(ES8390_MAIN_CLOCK_DIVIDER1, 0x00);
    res &= writeRegister(ES8390_MASTER_CLOCK_MULTIPLICATION, 0x10);
    res &= writeRegister(ES8390_MAIN_CLOCK_MUX1, 0x00);
    res &= writeRegister(ES8390_MAIN_CLOCK_MUX2, 0xC0);
    res &= writeRegister(ES8390_ADC_CLOCK_CONTROL, 0x00);
    res &= writeRegister(ES8390_DAC_CLOCK_CONTROL1, 0xC0);
    res &= writeRegister(ES8390_DAC_CLOCK_CONTROL2, 0x80);
    res &= writeRegister(ES8390_MASTER_SCLK_DIVIDER, 0x04);
    res &= writeRegister(ES8390_MASTER_LRCK_DIVIDER1, 0x01);
    res &= writeRegister(ES8390_MASTER_LRCK_DIVIDER2, 0x00);
    res &= writeRegister(ES8390_OSC_CLOCK_CONTROL, 0x10);
    res &= writeRegister(ES8390_ADC_OSR_CONTROL, 0x1F);
    res &= writeRegister(ES8390_ADC_DSP_COUNTER, 0x7F);
    res &= writeRegister(ES8390_ADC_SP_CONTROL, 0xC0);
    res &= writeRegister(0x30, 0xF4);
    res &= writeRegister(ES8390_DAC_DSM_COUNTER, 0x7F);
    res &= writeRegister(ES8390_DAC_DSP_COUNTER, 0x7F);
    res &= writeRegister(ES8390_DAC_MISC_CONTROL1, 0x10);
    res &= writeRegister(ES8390_DAC_VC_RAMP, 0x0F);
    res &= writeRegister(0x4C, 0xC0);
    res &= writeRegister(ES8390_RESET, 0x00);
    res &= writeRegister(ES8390_CLOCK_OFF1, 0xC1);
    res &= writeRegister(ES8390_RESET, 0x01);
    res &= writeRegister(ES8390_DAC_RESET, 0x02);

    // Keep the unused DAC silent.
    res &= updateBits(ES8390_ADC_SP_CONTROL, 0x03, 0x03);
    res &= updateBits(ES8390_DAC_SERIAL_PORT, 0x03, 0x03);
    res &= writeRegister(ES8390_DAC1_VOLUME, 0x00);
    res &= writeRegister(ES8390_DAC2_VOLUME, 0x00);
    return res;
}

bool ES8390::standby()
{
    bool res = true;
    res &= updateBits(ES8390_ADC_HPF_CONTROL1, 0x0F, 0x04);
    res &= updateBits(ES8390_ADC_HPF_CONTROL2, 0x0F, 0x04);
    res &= writeRegister(ES8390_CSM_JUMP_CONTROL, 0xD4);
    delay(70);
    res &= writeRegister(ES8390_ANALOG_ENABLE1, 0x59);
    res &= writeRegister(ES8390_ADC_ANALOG_ENABLE, 0x00);
    res &= writeRegister(ES8390_CLOCK_OFF1, 0x00);
    res &= writeRegister(ES8390_RESET, 0x3E);
    res &= updateBits(ES8390_DAC_MISC_CONTROL2, 0x80, 0x80);
    delay(8);
    res &= updateBits(ES8390_DAC_MISC_CONTROL2, 0x80, 0x00);
    return res;
}

bool ES8390::powerUp()
{
    bool res = true;
    res &= updateBits(ES8390_DAC_ANALOG_CONTROL, 0x20, 0x20);
    res &= writeRegister(ES8390_ANALOG_ENABLE1, 0xD9);
    res &= writeRegister(ES8390_ADC_ANALOG_ENABLE, 0x8F);
    res &= writeRegister(ES8390_CSM_JUMP_CONTROL, 0xE4);
    res &= writeRegister(ES8390_RESET, 0x01);
    res &= writeRegister(ES8390_CLOCK_OFF1, 0xC3);
    return res;
}

bool ES8390::writeClockRegisters(uint32_t sample_rate)
{
    const uint8_t* values = nullptr;
    switch (sample_rate) {
        case 8000:
            values = kClockValues8k;
            break;
        case 16000:
            values = kClockValues16k;
            break;
        case 44100:
        case 48000:
            values = kClockValues44k48k;
            break;
        default:
            return false;
    }

    bool res = true;
    for (size_t i = 0; i < sizeof(kClockRegisters) / sizeof(kClockRegisters[0]); ++i) {
        res &= writeRegister(kClockRegisters[i], values[i]);
    }

    uint8_t hpfl = 0;
    uint8_t hpfr = 0;
    res &= hpfCoefficients(sample_rate, hpfl, hpfr);
    res &= updateBits(ES8390_ADC_HPF_CONTROL1, 0x0F, hpfl);
    res &= updateBits(ES8390_ADC_HPF_CONTROL2, 0x0F, hpfr);
    return res;
}

bool ES8390::hpfCoefficients(uint32_t sample_rate, uint8_t& hpfl, uint8_t& hpfr) const
{
    if (!isSupportedSampleRate(sample_rate)) {
        return false;
    }
    // Keep the high-pass corner near 16 Hz, as the reference driver does.
    int target    = static_cast<int>(16 * 48000 / sample_rate);
    int best_diff = -1;
    hpfl          = 4;
    hpfr          = 4;
    for (int row = 0; row < 10; ++row) {
        for (int col = row; col < 10; ++col) {
            int value = kHpfTable[row][col];
            int diff  = value > target ? value - target : target - value;
            if (best_diff < 0 || diff < best_diff) {
                best_diff = diff;
                hpfl      = static_cast<uint8_t>(col + 4);
                hpfr      = static_cast<uint8_t>(row + 4);
            }
        }
    }
    return true;
}

bool ES8390::unmute()
{
    return updateBits(ES8390_ADC_SP_CONTROL, ES8390_ADC_P2S_MUTE_MASK, 0x00);
}

bool ES8390::updateBits(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t old = 0;
    if (!readRegister(reg, old)) {
        return false;
    }
    return writeRegister(reg, (old & ~mask) | (value & mask));
}
