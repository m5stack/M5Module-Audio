/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "M5Module_AudioSeries.h"
#include "M5Unified.h"

namespace {

#if defined(SOC_HP_I2C_NUM)
constexpr int kI2cPortCount = SOC_HP_I2C_NUM;
#elif defined(SOC_I2C_NUM)
constexpr int kI2cPortCount = SOC_I2C_NUM;
#else
constexpr int kI2cPortCount = 2;
#endif

bool pinsMatch(const m5::I2C_Class& bus, uint8_t sda, uint8_t scl)
{
    return bus.isEnabled() && bus.getSDA() == static_cast<int>(sda) && bus.getSCL() == static_cast<int>(scl);
}

m5::I2C_Class& selectBus(m5::I2C_Class& custom, m5::I2C_Class& preferred, m5::I2C_Class& secondary, uint8_t sda,
                         uint8_t scl)
{
    // Reuse M5Unified's own bus objects when they already own these pins, so
    // shared buses (touch/PMIC) and LP I2C stay under M5Unified control.
    if (pinsMatch(preferred, sda, scl)) {
        return preferred;
    }
    if (pinsMatch(secondary, sda, scl)) {
        return secondary;
    }

    i2c_port_t port = I2C_NUM_0;
    bool found_free = false;
    for (int candidate = 0; candidate < kI2cPortCount; ++candidate) {
        bool used = (M5.In_I2C.isEnabled() && M5.In_I2C.getPort() == candidate) ||
                    (M5.Ex_I2C.isEnabled() && M5.Ex_I2C.getPort() == candidate);
        if (!used) {
            port       = static_cast<i2c_port_t>(candidate);
            found_free = true;
            break;
        }
    }
    if (!found_free && preferred.isEnabled()) {
        port = preferred.getPort();
    }
    custom.begin(port, sda, scl);
    return custom;
}

bool probeAddress(m5::I2C_Class& bus, uint8_t addr, uint8_t attempts = 1)
{
    for (uint8_t i = 0; i < attempts; ++i) {
        if (bus.scanID(addr, 400000)) {
            return true;
        }
        if (i + 1 < attempts) {
            delay(100);
        }
    }
    return false;
}

}  // namespace

bool M5ModuleAudioSeries::begin(audio_s1_position_t s1_position, audio_i2c_bus_t hifi_i2c_bus)
{
    uint8_t audio_sda        = M5.getPin(m5::pin_name_t::in_i2c_sda);
    uint8_t audio_scl        = M5.getPin(m5::pin_name_t::in_i2c_scl);
    m5::I2C_Class& audio_bus = selectBus(_custom_i2c, M5.In_I2C, M5.Ex_I2C, audio_sda, audio_scl);

    bool ok = false;
    if (probeAddress(audio_bus, ES8388_ADDR)) {
        _kind = ModuleType::Audio;
        ok    = _audio.begin(audio_bus, s1_position);
    } else {
        uint8_t hifi_sda =
            M5.getPin(hifi_i2c_bus == AUDIO_I2C_EXT ? m5::pin_name_t::mbus_pin19 : m5::pin_name_t::mbus_pin17);
        uint8_t hifi_scl =
            M5.getPin(hifi_i2c_bus == AUDIO_I2C_EXT ? m5::pin_name_t::mbus_pin20 : m5::pin_name_t::mbus_pin18);
        m5::I2C_Class& preferred = (hifi_i2c_bus == AUDIO_I2C_EXT) ? M5.Ex_I2C : M5.In_I2C;
        m5::I2C_Class& secondary = (hifi_i2c_bus == AUDIO_I2C_EXT) ? M5.In_I2C : M5.Ex_I2C;
        m5::I2C_Class& hifi_bus  = selectBus(_custom_i2c, preferred, secondary, hifi_sda, hifi_scl);
        if (probeAddress(hifi_bus, ES8156_ADDR, 3) || probeAddress(hifi_bus, ES8390_ADDR, 3)) {
            _kind = ModuleType::HiFi;
            ok    = _hifi.begin(hifi_bus, s1_position);
        }
    }
    if (!ok) {
        _kind = ModuleType::None;
    }
    return ok;
}

uint8_t M5ModuleAudioSeries::getFirmwareVersion()
{
    return isHiFi() ? _hifi.getFirmwareVersion() : _audio.getFirmwareVersion();
}

uint8_t M5ModuleAudioSeries::getHPInsertStatus()
{
    return isHiFi() ? _hifi.getHPInsertStatus() : _audio.getHPInsertStatus();
}

void M5ModuleAudioSeries::setHPMode(audio_hpmode_t mode)
{
    if (isHiFi()) {
        _hifi.setHPMode(mode);
    } else {
        _audio.setHPMode(mode);
    }
}

void M5ModuleAudioSeries::setMICStatus(audio_mic_t status)
{
    if (isHiFi()) {
        _hifi.setMICStatus(status);
    } else {
        _audio.setMICStatus(status);
    }
}

void M5ModuleAudioSeries::setHPMic(bool enable)
{
    if (isHiFi()) {
        _hifi.setHPMic(enable);
    } else {
        _audio.setHPMic(enable);
    }
}

void M5ModuleAudioSeries::setRGBBrightness(uint8_t brightness)
{
    if (isHiFi()) {
        _hifi.setRGBBrightness(brightness);
    } else {
        _audio.setRGBBrightness(brightness);
    }
}

void M5ModuleAudioSeries::setRGBLED(uint8_t num, uint32_t color)
{
    if (isHiFi()) {
        _hifi.setRGBLED(num, color);
    } else {
        _audio.setRGBLED(num, color);
    }
}

void M5ModuleAudioSeries::setMicAdcVolume(uint8_t volume)
{
    if (isHiFi()) {
        _hifi.setMicAdcVolume(volume);
    } else {
        _audio.setMicAdcVolume(volume);
    }
}

void M5ModuleAudioSeries::setSpeakerVolume(int volume)
{
    if (isHiFi()) {
        _hifi.setSpeakerVolume(volume);
    } else {
        _audio.setSpeakerVolume(volume);
    }
}

bool M5ModuleAudioSeries::record(uint8_t* buffer, int size)
{
    return isHiFi() ? _hifi.record(buffer, size) : _audio.record(buffer, size);
}

bool M5ModuleAudioSeries::play(const uint8_t* buffer, int size)
{
    return isHiFi() ? _hifi.play(buffer, size) : _audio.play(buffer, size);
}

bool M5ModuleAudioSeries::play(FS& fs, const char* filename)
{
    return isHiFi() ? _hifi.play(fs, filename) : _audio.play(fs, filename);
}
