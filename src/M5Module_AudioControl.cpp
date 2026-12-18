/*
 * SPDX-FileCopyrightText: 2024 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "M5Module_AudioControl.h"

#define TAG "M5ModuleAudio"

M5ModuleAudioControl::M5ModuleAudioControl()
    : _i2c(nullptr), _i2c_speed(400000), _addr(I2C_ADDR), _fw_version(0), _line_mic_status(AUDIO_MIC_OPEN)
{
}

bool M5ModuleAudioControl::beginExpander(m5::I2C_Class& i2c, uint8_t addr, uint32_t speed, uint8_t attempts,
                                         uint32_t retryDelayMs)
{
    _i2c       = &i2c;
    _i2c_speed = speed;
    _addr      = addr;

    ESP_LOGI(TAG, "I2C initialized");
    delay(10);

    // The expander sits behind the isolation barrier on Module-HiFi and may
    // answer late, so allow the caller to request several read attempts.
    bool probed = false;
    for (uint8_t attempt = 0; attempt < attempts; ++attempt) {
        uint8_t version = 0;
        if (readBytes(_addr, FIRMWARE_VERSION, &version, 1)) {
            _fw_version = version;
            probed      = true;
            break;
        }
        if (attempt + 1 < attempts) {
            delay(retryDelayMs);
        }
    }
    if (!probed) {
        return false;
    }

    // Cache the saved LINE/MIC state so setHPMic(false) can restore it.
    uint8_t mic_data = 0;
    if (readBytes(_addr, MICROPHONE_STATUS, &mic_data, 1)) {
        _line_mic_status = (mic_data == AUDIO_MIC_CLOSE) ? AUDIO_MIC_CLOSE : AUDIO_MIC_OPEN;
    } else {
        _line_mic_status = AUDIO_MIC_OPEN;
    }

    if (_fw_version >= FIRMWARE_VERSION_V11) {
        // Firmware 0x02 adds the headset microphone relay on 0x11. Match its
        // power-on default: relay off, LINE/MIC path selected.
        setHPMICStatus(AUDIO_HP_MIC_OFF);
        ESP_LOGI(TAG, "Expander firmware 0x%02X, headset MIC path disabled", _fw_version);
    } else {
        ESP_LOGI(TAG, "Expander firmware 0x%02X", _fw_version);
    }
    return true;
}

void M5ModuleAudioControl::setMICStatus(audio_mic_t status)
{
    uint8_t data = static_cast<uint8_t>(status);
    writeBytes(_addr, MICROPHONE_STATUS, &data, 1);
}

void M5ModuleAudioControl::setHPMode(audio_hpmode_t mode)
{
    uint8_t data = static_cast<uint8_t>(mode);
    writeBytes(_addr, HEADPHONE_MODE, &data, 1);
}

void M5ModuleAudioControl::setHPMICStatus(audio_hp_mic_t status)
{
    uint8_t data = static_cast<uint8_t>(status);
    writeBytes(_addr, HEADPHONE_MIC_STATUS, &data, 1);
}

void M5ModuleAudioControl::setHPMic(bool enable)
{
    if (_fw_version < FIRMWARE_VERSION_V11) {
        // v1.0 firmware has no relay; the shared MIC/LINE switch is the only control.
        setMICStatus(enable ? AUDIO_MIC_OPEN : AUDIO_MIC_CLOSE);
        return;
    }

    if (enable) {
        // Keep the previous LINE/MIC state and close it before the relay
        // closes, so LINE/MIC and the headset microphone are never both on.
        if (getHPMICStatus() != AUDIO_HP_MIC_ON) {
            _line_mic_status = getMICStatus();
        }
        setMICStatus(AUDIO_MIC_CLOSE);
        setHPMICStatus(AUDIO_HP_MIC_ON);
    } else {
        setHPMICStatus(AUDIO_HP_MIC_OFF);
        setMICStatus(_line_mic_status);
    }
}

void M5ModuleAudioControl::setRGBBrightness(uint8_t brightness)
{
    if (brightness > 100) brightness = 100;
    writeBytes(_addr, RGB_LED_BRIGHTNESS, &brightness, 1);
}

void M5ModuleAudioControl::setRGBLED(uint8_t num, uint32_t color)
{
    if (num > 2) num = 2;
    uint8_t rgb[3] = {static_cast<uint8_t>((color >> 16) & 0xFF), static_cast<uint8_t>((color >> 8) & 0xFF),
                      static_cast<uint8_t>(color & 0xFF)};
    writeBytes(_addr, static_cast<uint8_t>(RGB_LED + num * 3), rgb, 3);
}

uint8_t M5ModuleAudioControl::setI2CAddress(uint8_t newAddr)
{
    if (newAddr < I2C_ADDR_MIN || newAddr > I2C_ADDR_MAX || isReservedI2CAddress(newAddr)) {
        ESP_LOGI(TAG, "Invalid or reserved I2C address 0x%02X", newAddr);
        return _addr;
    }
    if (newAddr == _addr) {
        return _addr;
    }

    delay(2);
    writeBytes(_addr, I2C_ADDRESS, &newAddr, 1);
    _addr = newAddr;
    delay(200);
    return _addr;
}

void M5ModuleAudioControl::setFlashWriteBack()
{
    uint8_t data = 1;
    writeBytes(_addr, FLASH_WRITE, &data, 1);
    delay(20);
}

audio_mic_t M5ModuleAudioControl::getMICStatus()
{
    uint8_t data = 0;
    readBytes(_addr, MICROPHONE_STATUS, &data, 1);
    return static_cast<audio_mic_t>(data);
}

audio_hpmode_t M5ModuleAudioControl::getHPMode()
{
    uint8_t data = 0;
    readBytes(_addr, HEADPHONE_MODE, &data, 1);
    return static_cast<audio_hpmode_t>(data);
}

uint8_t M5ModuleAudioControl::getHPInsertStatus()
{
    uint8_t data = 0;
    readBytes(_addr, HEADPHONE_INSERT_STATUS, &data, 1);
    return data;
}

audio_hp_mic_t M5ModuleAudioControl::getHPMICStatus()
{
    uint8_t data = 0;
    readBytes(_addr, HEADPHONE_MIC_STATUS, &data, 1);
    return static_cast<audio_hp_mic_t>(data);
}

bool M5ModuleAudioControl::getHPMic()
{
    if (_fw_version < FIRMWARE_VERSION_V11) {
        return getMICStatus() == AUDIO_MIC_OPEN;
    }
    return getHPMICStatus() == AUDIO_HP_MIC_ON;
}

uint8_t M5ModuleAudioControl::getRGBBrightness()
{
    uint8_t data = 0;
    readBytes(_addr, RGB_LED_BRIGHTNESS, &data, 1);
    return data;
}

uint32_t M5ModuleAudioControl::getRGBLED(uint8_t num)
{
    if (num > 2) num = 2;
    uint8_t rgb[3] = {0};
    if (!readBytes(_addr, static_cast<uint8_t>(RGB_LED + num * 3), rgb, 3)) {
        return 0;
    }
    return (static_cast<uint32_t>(rgb[0]) << 16) | (static_cast<uint32_t>(rgb[1]) << 8) | rgb[2];
}

uint8_t M5ModuleAudioControl::getFirmwareVersion()
{
    uint8_t version = 0;
    readBytes(_addr, FIRMWARE_VERSION, &version, 1);
    return version;
}

uint8_t M5ModuleAudioControl::getI2CAddress()
{
    uint8_t address = _addr;
    readBytes(_addr, I2C_ADDRESS, &address, 1);
    return address;
}

bool M5ModuleAudioControl::writeBytes(uint8_t addr, uint8_t reg, const uint8_t* buffer, uint8_t length)
{
    return _i2c != nullptr && _i2c->writeRegister(addr, reg, buffer, length, _i2c_speed);
}

bool M5ModuleAudioControl::readBytes(uint8_t addr, uint8_t reg, uint8_t* buffer, uint8_t length)
{
    return _i2c != nullptr && _i2c->readRegister(addr, reg, buffer, length, _i2c_speed);
}

bool M5ModuleAudioControl::isReservedI2CAddress(uint8_t addr) const
{
    (void)addr;
    return false;
}
