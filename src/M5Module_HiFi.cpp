/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "M5Module_HiFi.h"

#define TAG "M5ModuleHiFi"

namespace {

bool sampleRateSupported(uint32_t sample_rate)
{
    return sample_rate == 8000 || sample_rate == 16000 || sample_rate == 44100 || sample_rate == 48000;
}

}  // namespace

#if USE_NEW_I2S_API
M5ModuleHiFi::M5ModuleHiFi()
{
}
#else
M5ModuleHiFi::M5ModuleHiFi(i2s_port_t i2s_num) : i2s_num(i2s_num)
{
}
#endif

M5ModuleHiFi::~M5ModuleHiFi()
{
#if USE_NEW_I2S_API
    if (_i2s_initialized) {
        I2S.end();
        _i2s_initialized = false;
    }
#else
    if (_i2s_initialized) {
        i2s_driver_uninstall(i2s_num);
        _i2s_initialized = false;
    }
#endif
    if (_dac != nullptr) {
        delete _dac;
        _dac = nullptr;
    }
    if (_adc != nullptr) {
        delete _adc;
        _adc = nullptr;
    }
}

bool M5ModuleHiFi::begin(m5::I2C_Class& i2c, audio_s1_position_t s1_position, uint8_t addr, uint32_t speed,
                         int sample_rate)
{
    if (!sampleRateSupported(static_cast<uint32_t>(sample_rate))) {
        ESP_LOGI(TAG, "Unsupported sample rate: %d", sample_rate);
        return false;
    }

#if USE_NEW_I2S_API
    if (_i2s_initialized) {
        I2S.end();
        _i2s_initialized = false;
    }
#else
    if (_i2s_initialized) {
        i2s_driver_uninstall(i2s_num);
        _i2s_initialized = false;
    }
#endif
    if (_dac != nullptr) {
        delete _dac;
        _dac = nullptr;
    }
    if (_adc != nullptr) {
        delete _adc;
        _adc = nullptr;
    }

    uint8_t mbus22 = M5.getPin(m5::pin_name_t::mbus_pin22);
    uint8_t mbus24 = M5.getPin(m5::pin_name_t::mbus_pin24);
    uint8_t bck    = (s1_position == AUDIO_S1_A) ? mbus22 : mbus24;
    uint8_t mck    = (s1_position == AUDIO_S1_A) ? mbus24 : mbus22;
    uint8_t di     = M5.getPin(m5::pin_name_t::mbus_pin26);
    uint8_t ws     = M5.getPin(m5::pin_name_t::mbus_pin21);
    uint8_t do_    = M5.getPin(m5::pin_name_t::mbus_pin23);

    ESP_LOGI(TAG, "I2C SDA: %d, SCL: %d", i2c.getSDA(), i2c.getSCL());
    ESP_LOGI(TAG, "I2S SW1: %s, MCK: %d, DI: %d, WS: %d, DO: %d, BCK: %d", s1_position == AUDIO_S1_A ? "A" : "B", mck,
             di, ws, do_, bck);

    _sample_rate_hz = sample_rate;
    _i2s_mck        = mck;
    _i2s_di         = di;
    _i2s_ws         = ws;
    _i2s_do         = do_;
    _i2s_bck        = bck;

    // The expander sits behind the isolation barrier and may answer late.
    if (!beginExpander(i2c, addr, speed, 3, 100)) {
        ESP_LOGI(TAG, "Expander at 0x%02X does not respond", addr);
        return false;
    }
    for (uint8_t i = 0; i < 3; ++i) {
        setRGBLED(i, 0);
    }

    if (!codecInit(static_cast<uint32_t>(sample_rate))) {
        ESP_LOGI(TAG, "Codec initialization failed");
        return false;
    }
    if (!i2sDriverInit(sample_rate)) {
        ESP_LOGI(TAG, "I2S driver initialization failed");
        return false;
    }
    return true;
}

bool M5ModuleHiFi::isReservedI2CAddress(uint8_t addr) const
{
    return addr == ES8156_ADDR || addr == ES8390_ADDR;
}

bool M5ModuleHiFi::codecInit(uint32_t sample_rate)
{
    _dac = new ES8156(_i2c, ES8156_ADDR, _i2c_speed);
    if (!_dac->init(sample_rate)) {
        ESP_LOGI(TAG, "ES8156 DAC initialization failed");
        return false;
    }

    _adc = new ES8390(_i2c, ES8390_ADDR, _i2c_speed);
    if (!_adc->init(sample_rate)) {
        ESP_LOGI(TAG, "ES8390 ADC initialization failed");
        return false;
    }

    // Both CON1 and the headset microphone arrive on the MIC1 pair.
    bool res = true;
    res &= _adc->setInput(ES8390::INPUT1, ES8390::INPUT1);
    _mic_gain_db = 18.0f;
    res &= _adc->setMicGain(_mic_gain_db);
    _mic_gain_db = _adc->getMicGain();
    _adc_volume  = 100;
    res &= _adc->setADCVolume(_adc_volume);
    res &= _dac->setDACVolume(60);
    _adc_dirty = false;
    return res;
}

bool M5ModuleHiFi::resetAdc(uint32_t sample_rate)
{
    if (_adc == nullptr) {
        return false;
    }
    bool ok = _adc->init(sample_rate);
    ok &= _adc->setInput(ES8390::INPUT1, ES8390::INPUT1);
    ok &= _adc->setMicGain(_mic_gain_db);
    ok &= _adc->setADCVolume(_adc_volume);
    if (ok) {
        _adc_dirty = false;
        // Discard the RX DMA backlog captured while the ADC was silent so the
        // next read starts with fresh samples.
        uint8_t discard[256];
#if USE_NEW_I2S_API
        size_t remaining = 6 * 240 * 4;  // dma_desc_num * dma_frame_num * 4 bytes/frame
        while (remaining > 0) {
            size_t chunk = remaining < sizeof(discard) ? remaining : sizeof(discard);
            if (I2S.readBytes(reinterpret_cast<char*>(discard), chunk) != chunk) {
                break;
            }
            remaining -= chunk;
        }
#else
        size_t remaining = 8 * 512 * 4;  // dma_buf_count * dma_buf_len * 4 bytes/frame
        while (remaining > 0) {
            size_t chunk      = remaining < sizeof(discard) ? remaining : sizeof(discard);
            size_t bytes_read = 0;
            if (i2s_read(i2s_num, discard, chunk, &bytes_read, pdMS_TO_TICKS(20)) != ESP_OK || bytes_read == 0) {
                break;
            }
            remaining -= bytes_read < remaining ? bytes_read : remaining;
        }
#endif
    }
    return ok;
}

bool M5ModuleHiFi::ensureAdcReady()
{
    if (_adc == nullptr) {
        return false;
    }
    if (!_adc_dirty) {
        return true;
    }
    return resetAdc(static_cast<uint32_t>(_sample_rate_hz));
}

bool M5ModuleHiFi::setSpeakerVolume(int volume)
{
    if (volume < 0 || volume > 100) {
        ESP_LOGI(TAG, "Volume out of range (0-100)");
        return false;
    }
    if (_dac == nullptr) {
        ESP_LOGI(TAG, "ES8156 DAC is not initialized");
        return false;
    }
    return _dac->setDACVolume(static_cast<uint8_t>(volume));
}

uint8_t M5ModuleHiFi::getSpeakerVolume()
{
    if (_dac == nullptr) {
        return 0;
    }
    return _dac->getDACVolume();
}

bool M5ModuleHiFi::setMute(bool mute)
{
    if (_dac == nullptr) {
        ESP_LOGI(TAG, "ES8156 DAC is not initialized");
        return false;
    }
    return _dac->setMute(mute);
}

bool M5ModuleHiFi::setMicGain(float db)
{
    if (_adc == nullptr) {
        ESP_LOGI(TAG, "ES8390 ADC is not initialized");
        return false;
    }
    bool ok = _adc->setMicGain(db);
    if (ok) {
        _mic_gain_db = _adc->getMicGain();
    }
    return ok;
}

float M5ModuleHiFi::getMicGain()
{
    if (_adc == nullptr) {
        return _mic_gain_db;
    }
    return _adc->getMicGain();
}

bool M5ModuleHiFi::setMicAdcVolume(uint8_t volume)
{
    if (volume > 100) {
        ESP_LOGI(TAG, "ADC volume out of range (0-100)");
        return false;
    }
    if (_adc == nullptr) {
        ESP_LOGI(TAG, "ES8390 ADC is not initialized");
        return false;
    }
    bool ok = _adc->setADCVolume(volume);
    if (ok) {
        _adc_volume = volume;
    }
    return ok;
}

uint8_t M5ModuleHiFi::getMicAdcVolume()
{
    if (_adc == nullptr) {
        return _adc_volume;
    }
    return _adc->getADCVolume();
}

bool M5ModuleHiFi::setSampleRate(hifi_sample_rate_t rate)
{
    uint32_t sample_rate = static_cast<uint32_t>(rate);
    if (!sampleRateSupported(sample_rate)) {
        ESP_LOGI(TAG, "Unsupported sample rate: %lu", static_cast<unsigned long>(sample_rate));
        return false;
    }

    if (_i2s_initialized) {
#if USE_NEW_I2S_API
        if (!I2S.configureRX(sample_rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
            ESP_LOGI(TAG, "Failed to set I2S RX sample rate");
            return false;
        }
        if (!I2S.configureTX(sample_rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
            ESP_LOGI(TAG, "Failed to set I2S TX sample rate");
            return false;
        }
#else
        if (i2s_set_clk(i2s_num, sample_rate, i2s_cfg.bits_per_sample, I2S_CHANNEL_STEREO) != ESP_OK) {
            ESP_LOGI(TAG, "Failed to set I2S sample rate");
            return false;
        }
        i2s_cfg.sample_rate = sample_rate;
#endif
    }

    _sample_rate_hz = static_cast<int>(sample_rate);
    if (_dac != nullptr && !_dac->setSampleRate(sample_rate)) {
        return false;
    }
    if (_adc != nullptr && !resetAdc(sample_rate)) {
        return false;
    }
    return true;
}

int M5ModuleHiFi::getSampleRate() const
{
    return _sample_rate_hz;
}

bool M5ModuleHiFi::i2sDriverInit(int sample_rate)
{
    _i2s_initialized = false;
#if USE_NEW_I2S_API
    I2S.setPins(_i2s_bck, _i2s_ws, _i2s_do, _i2s_di, _i2s_mck);  // SCK, WS, SDOUT, SDIN, MCLK
    if (!I2S.begin(I2S_MODE_STD, sample_rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        ESP_LOGI(TAG, "Failed to initialize I2S (new API)");
        return false;
    }
    _i2s_initialized = true;
    return true;
#else
    i2s_cfg.mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX);
    i2s_cfg.sample_rate          = (uint32_t)sample_rate;
    i2s_cfg.bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT;
    i2s_cfg.channel_format       = I2S_CHANNEL_FMT_RIGHT_LEFT;
    i2s_cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    i2s_cfg.intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1;
    i2s_cfg.dma_buf_count        = 8;
    i2s_cfg.dma_buf_len          = 512;
    i2s_cfg.use_apll             = false;
    i2s_cfg.tx_desc_auto_clear   = true;
    i2s_cfg.fixed_mclk           = 0;

#if defined(CONFIG_IDF_TARGET_ESP32)
    // ESP-IDF 4.x on ESP32 still needs CLK_OUT1 routed explicitly for MCLK.
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO0_U, FUNC_GPIO0_CLK_OUT1);
    WRITE_PERI_REG(PIN_CTRL, 0xFFF0);
#endif

    i2s_pin_cfg.mck_io_num   = _i2s_mck;
    i2s_pin_cfg.bck_io_num   = _i2s_bck;
    i2s_pin_cfg.ws_io_num    = _i2s_ws;
    i2s_pin_cfg.data_out_num = _i2s_do;
    i2s_pin_cfg.data_in_num  = _i2s_di;

    if (i2s_driver_install(i2s_num, &i2s_cfg, 0, NULL) != ESP_OK) {
        ESP_LOGI(TAG, "Failed to install I2S driver");
        return false;
    }
    if (i2s_set_pin(i2s_num, &i2s_pin_cfg) != ESP_OK) {
        ESP_LOGI(TAG, "Failed to set I2S pins");
        return false;
    }
    if (i2s_set_clk(i2s_num, i2s_cfg.sample_rate, i2s_cfg.bits_per_sample, I2S_CHANNEL_STEREO) != ESP_OK) {
        ESP_LOGI(TAG, "Failed to set I2S clock");
        return false;
    }
    i2s_zero_dma_buffer(i2s_num);
    i2s_start(i2s_num);
    _i2s_initialized = true;
    return true;
#endif
}

int M5ModuleHiFi::getBufferSize(int duration, int sample_rate)
{
    if (!sample_rate) {
        sample_rate = _sample_rate_hz;
    }
    return duration * sample_rate * 2 * 2;  // sample_rate * bytes_per_sample * channels
}

int M5ModuleHiFi::getDuration(int size, int sample_rate)
{
    if (!sample_rate) {
        sample_rate = _sample_rate_hz;
    }
    if (sample_rate <= 0) {
        return 0;
    }
    return size / (sample_rate * 2 * 2);
}

bool M5ModuleHiFi::record(FS& fs, const char* filename, int size)
{
    if (!ensureAdcReady()) {
        ESP_LOGI(TAG, "ES8390 ADC is not ready");
        return false;
    }

    File file = fs.open(filename, FILE_WRITE);
    if (!file) {
        ESP_LOGI(TAG, "Failed to open file for recording");
        return false;
    }

    const size_t CHUNK_SIZE = 1024;
    uint8_t buffer[CHUNK_SIZE];
    size_t total_bytes_to_record = size;
    size_t bytes_recorded        = 0;

    while (bytes_recorded < total_bytes_to_record) {
        size_t bytes_to_read = CHUNK_SIZE;
        if (bytes_recorded + CHUNK_SIZE > total_bytes_to_record) {
            bytes_to_read = total_bytes_to_record - bytes_recorded;
        }

        size_t bytes_read = 0;
#if USE_NEW_I2S_API
        bytes_read = I2S.readBytes(reinterpret_cast<char*>(buffer), bytes_to_read);
        if (bytes_read != bytes_to_read) {
            ESP_LOGI(TAG, "Recording failed during I2S read");
            file.close();
            return false;
        }
#else
        esp_err_t err = i2s_read(i2s_num, buffer, bytes_to_read, &bytes_read, portMAX_DELAY);
        if (err != ESP_OK || bytes_read != bytes_to_read) {
            ESP_LOGI(TAG, "Recording failed during I2S read");
            file.close();
            return false;
        }
#endif
        file.write(buffer, bytes_read);
        bytes_recorded += bytes_read;
    }

    file.close();
    return true;
}

bool M5ModuleHiFi::record(uint8_t* buffer, int size)
{
    if (!ensureAdcReady()) {
        ESP_LOGI(TAG, "ES8390 ADC is not ready");
        return false;
    }

    size_t bytes_to_record = size;
    memset(buffer, 0, bytes_to_record);

    size_t bytes_read = 0;
#if USE_NEW_I2S_API
    bytes_read = I2S.readBytes(reinterpret_cast<char*>(buffer), bytes_to_record);
    if (bytes_read != bytes_to_record) {
        ESP_LOGI(TAG, "Recording failed during I2S read");
        return false;
    }
#else
    esp_err_t err = i2s_read(i2s_num, buffer, bytes_to_record, &bytes_read, getDuration(size) * 1000 + 1000);
    if (err != ESP_OK || bytes_read != bytes_to_record) {
        ESP_LOGI(TAG, "Recording failed");
        return false;
    }
#endif
    return true;
}

bool M5ModuleHiFi::play(FS& fs, const char* filename)
{
#if !USE_NEW_I2S_API
    // Legacy half-duplex path: reinitialize the ADC before the next capture.
    _adc_dirty = true;
#endif

    File file = fs.open(filename, FILE_READ);
    if (!file) {
        ESP_LOGI(TAG, "Failed to open file for playback");
        return false;
    }

    const size_t CHUNK_SIZE = 1024;
    uint8_t buffer[CHUNK_SIZE];

    while (file.available()) {
        size_t bytes_to_read = CHUNK_SIZE;
        if (file.available() < CHUNK_SIZE) {
            bytes_to_read = file.available();
        }

        size_t bytes_read = file.read(buffer, bytes_to_read);
        if (bytes_read > 0) {
            size_t bytes_written = 0;
#if USE_NEW_I2S_API
            bytes_written = I2S.write(buffer, bytes_read);
            if (bytes_written != bytes_read) {
                ESP_LOGI(TAG, "Playback failed during I2S write");
                file.close();
                return false;
            }
#else
            esp_err_t err = i2s_write(i2s_num, buffer, bytes_read, &bytes_written, portMAX_DELAY);
            if (err != ESP_OK) {
                ESP_LOGI(TAG, "Playback failed during I2S write");
                file.close();
                return false;
            }
#endif
        }
    }

    file.close();
    return true;
}

bool M5ModuleHiFi::play(const uint8_t* buffer, int size)
{
#if !USE_NEW_I2S_API
    _adc_dirty = true;
#endif
    size_t bytes_written = 0;
#if USE_NEW_I2S_API
    bytes_written = I2S.write(buffer, size);
    if (bytes_written != static_cast<size_t>(size)) {
        ESP_LOGI(TAG, "Playback failed");
        return false;
    }
#else
    esp_err_t err = i2s_write(i2s_num, buffer, size, &bytes_written, portMAX_DELAY);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "Playback failed");
        return false;
    }
#endif
    return true;
}
