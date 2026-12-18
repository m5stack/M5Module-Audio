/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "es8156.hpp"
#include <math.h>

ES8156::ES8156(m5::I2C_Class* i2c, uint8_t address, uint32_t speed) : _i2c(i2c), _address(address), _speed(speed)
{
}

bool ES8156::init(uint32_t sample_rate)
{
    uint16_t chip_id = 0;
    if (!getChipId(chip_id) || chip_id != ES8156_CHIP_ID) {
        return false;
    }

    bool res = true;
    res &= setSampleRate(sample_rate);
    res &= reset();

    // Software mode, analog bias and power-up timing.
    res &= writeRegister(ES8156_MODE_CONFIG, ES8156_SOFT_MODE_SEL);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_1, 0x2A);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_2, 0x3C);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_3, 0x08);
    res &= writeRegister(ES8156_ANALOG_LOW_POWER, 0x07);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_4, 0x00);
    res &= writeRegister(ES8156_TIME_CONTROL_1, 0x01);
    res &= writeRegister(ES8156_TIME_CONTROL_2, 0x01);
    res &= writeRegister(ES8156_VOLUME_CONTROL, 0xBF);

    // MCLK = 256 x sample rate, 128 x oversampling, digital clocks on.
    res &= writeRegister(ES8156_MAIN_CLOCK_CONTROL, 0x21);
    res &= writeRegister(ES8156_P2S_CONTROL, 0x14);
    res &= writeRegister(ES8156_MISC_CONTROL_3, 0x00);
    res &= writeRegister(ES8156_CLOCK_OFF, 0x3F);
    res &= writeRegister(ES8156_RESET_CONTROL, ES8156_SEQ_DIS);
    res &= writeRegister(ES8156_RESET_CONTROL, ES8156_CSM_ON | ES8156_SEQ_DIS);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_5, 0x20);
    delay(20);

    // The I2S driver uses 16-bit Philips I2S.
    res &= setBitsPerSample(16);
    res &= setFormat(FORMAT_I2S);
    _muted = false;
    res &= setDACVolume(60);
    return res;
}

bool ES8156::deinit()
{
    bool res = true;
    res &= writeRegister(ES8156_VOLUME_CONTROL, 0x00);
    res &= writeRegister(ES8156_EQ_CONTROL_1, 0x02);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_2, 0x1F);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_3, 0x02);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_5, 0x21);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_5, 0x01);
    res &= writeRegister(ES8156_ANALOG_SYSTEM_5, 0x87);
    res &= writeRegister(ES8156_MISC_CONTROL_3, 0x01);
    res &= writeRegister(ES8156_MISC_CONTROL_2, 0x02);
    res &= writeRegister(ES8156_MISC_CONTROL_2, 0x01);
    res &= writeRegister(ES8156_CLOCK_OFF, 0x00);
    _muted = true;
    return res;
}

bool ES8156::setSampleRate(uint32_t sample_rate)
{
    // The default NFS configuration covers single-speed rates from 8000 Hz to
    // 48000 Hz with MCLK = 256 x sample rate. No register write is needed for
    // these rates; other clock ratios are not supported.
    if (sample_rate < MIN_SAMPLE_RATE || sample_rate > MAX_SAMPLE_RATE) {
        return false;
    }
    return true;
}

bool ES8156::setFormat(uint8_t format)
{
    if (format != FORMAT_I2S && format != FORMAT_LEFT_JUSTIFIED && format != FORMAT_DSP_A && format != FORMAT_DSP_B) {
        return false;
    }
    return updateBits(ES8156_SDP_INTERFACE_CONFIG_1, ES8156_SP_PROTOCOL_MASK, format);
}

bool ES8156::setBitsPerSample(uint8_t bits)
{
    uint8_t value = 0;
    switch (bits) {
        case 16:
            value = BITS_16;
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
    return updateBits(ES8156_SDP_INTERFACE_CONFIG_1, ES8156_SP_WORD_LENGTH_MASK, value);
}

bool ES8156::setDACVolume(uint8_t volume)
{
    if (volume > 100) volume = 100;
    _volume = volume;
    if (_muted) {
        return true;
    }
    return writeVolume(volume);
}

uint8_t ES8156::getDACVolume() const
{
    return _volume;
}

bool ES8156::setMute(bool mute)
{
    if (mute == _muted) {
        return true;
    }
    _muted = mute;
    return writeVolume(mute ? 0 : _volume);
}

bool ES8156::isMuted() const
{
    return _muted;
}

bool ES8156::getChipId(uint16_t& chip_id)
{
    uint8_t high = 0;
    uint8_t low  = 0;
    if (!readRegister(ES8156_CHIP_ID1, high) || !readRegister(ES8156_CHIP_ID0, low)) {
        return false;
    }
    chip_id = (static_cast<uint16_t>(high) << 8) | low;
    return true;
}

bool ES8156::getChipVersion(uint8_t& version)
{
    uint8_t value = 0;
    if (!readRegister(ES8156_CHIP_VERSION, value)) {
        return false;
    }
    version = value >> 4;
    return true;
}

bool ES8156::writeRegister(uint8_t reg, uint8_t data)
{
    return _i2c->writeRegister(_address, reg, &data, 1, _speed);
}

bool ES8156::readRegister(uint8_t reg, uint8_t& data)
{
    return _i2c->readRegister(_address, reg, &data, 1, _speed);
}

bool ES8156::updateBits(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t old = 0;
    if (!readRegister(reg, old)) {
        return false;
    }
    return writeRegister(reg, (old & ~mask) | (value & mask));
}

bool ES8156::reset()
{
    bool res = writeRegister(ES8156_RESET_CONTROL, ES8156_RESET_ALL);
    delay(5);
    res &= writeRegister(ES8156_RESET_CONTROL, ES8156_CSM_ON | ES8156_SEQ_DIS);
    return res;
}

bool ES8156::writeVolume(uint8_t volume)
{
    // Volume 0 mutes the DAC. 1-100 maps linearly to amplitude, landing at
    // 0 dB for volume 100. The register is 0.5 dB per step with 0x00 at
    // -96 dB, so direct percentage scaling would make low volumes inaudible.
    uint8_t value = 0;
    if (volume > 0) {
        float db = 20.0f * log10f(static_cast<float>(volume) / 100.0f);
        int raw  = static_cast<int>(lroundf((db + 96.0f) / 0.5f));
        if (raw < 1) raw = 1;
        if (raw > 192) raw = 192;
        value = static_cast<uint8_t>(raw);
    }
    return writeRegister(ES8156_VOLUME_CONTROL, value);
}
