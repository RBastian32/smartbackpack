#include "bme280.hpp"
#include "esp_log.h"
#include <freertos/FreeRTOS.h>



esp_err_t BME280::init(i2c_master_bus_handle_t bus) {
    i2c_device_config_t bme280_cfg{};
    bme280_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    bme280_cfg.device_address = 0x77;
    bme280_cfg.scl_speed_hz = 100000;
    esp_err_t add_result = i2c_master_bus_add_device(bus, &bme280_cfg, &_dev);
    if(add_result != ESP_OK) {
        ESP_LOGE("BME280", "Failed to add device to I2C bus: %d", add_result);
        return add_result;
    }
    uint8_t id_reg = 0xD0;
    uint8_t chip_id = 0;
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &id_reg, 1, &chip_id, 1, 100);
    if(read_result != ESP_OK) {
        ESP_LOGE("BME280", "Failed to read chip ID: %d", read_result);
        return read_result;
    }
    if(chip_id != 0x60) {
        ESP_LOGE("BME280", "Unexpected chip ID: 0x%02X", chip_id);
        return ESP_ERR_NOT_FOUND;
    }
    
    uint8_t cal_reg = 0x88;
    uint8_t cal_bytes[6]{};
    esp_err_t cal_result = i2c_master_transmit_receive(_dev, &cal_reg, 1, cal_bytes, sizeof(cal_bytes), 100);

    if(cal_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Calibration read failed: %s", esp_err_to_name(cal_result));
        return cal_result;
    }

    dig_T1 = (cal_bytes[1] << 8) | cal_bytes[0];
    dig_T2 = static_cast<int16_t>((cal_bytes[3] << 8) | cal_bytes[2]);
    dig_T3 = static_cast<int16_t>((cal_bytes[5] << 8) | cal_bytes[4]);

    //pressure block

    uint8_t pressure_cal_reg = 0x8E;
    uint8_t pressure_cal_bytes[18]{};
    esp_err_t pressure_cal_result = i2c_master_transmit_receive(_dev, &pressure_cal_reg, 1, pressure_cal_bytes, sizeof(pressure_cal_bytes), 100);
    if(pressure_cal_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Pressure calibration read failed: %s", esp_err_to_name(pressure_cal_result));
        return pressure_cal_result; 
    }
    dig_P1 = (pressure_cal_bytes[1] << 8) | pressure_cal_bytes[0];
    dig_P2 = static_cast<int16_t>((pressure_cal_bytes[3] << 8) | pressure_cal_bytes[2]);
    dig_P3 = static_cast<int16_t>((pressure_cal_bytes[5] << 8) | pressure_cal_bytes[4]);
    dig_P4 = static_cast<int16_t>((pressure_cal_bytes[7] << 8) | pressure_cal_bytes[6]);
    dig_P5 = static_cast<int16_t>((pressure_cal_bytes[9] << 8) | pressure_cal_bytes[8]);
    dig_P6 = static_cast<int16_t>((pressure_cal_bytes[11] << 8) | pressure_cal_bytes[10]);
    dig_P7 = static_cast<int16_t>((pressure_cal_bytes[13] << 8) | pressure_cal_bytes[12]);
    dig_P8 = static_cast<int16_t>((pressure_cal_bytes[15] << 8) | pressure_cal_bytes[14]);
    dig_P9 = static_cast<int16_t>((pressure_cal_bytes[17] << 8) | pressure_cal_bytes[16]);

    //humidity block
    uint8_t humidity_cal_reg = 0xA1;
    uint8_t humidity_cal_bytes[1]{};
    esp_err_t humidity_cal_result = i2c_master_transmit_receive(_dev, &humidity_cal_reg, 1, humidity_cal_bytes, sizeof(humidity_cal_bytes), 100);
    if(humidity_cal_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Humidity calibration read failed: %s", esp_err_to_name(humidity_cal_result));
        return humidity_cal_result; 
    }
    dig_H1 = humidity_cal_bytes[0];

    uint8_t humidity_cal_reg2 = 0xE1;
    uint8_t humidity_cal_bytes2[7]{};
    esp_err_t humidity_cal_result2 = i2c_master_transmit_receive(_dev, &humidity_cal_reg2, 1, humidity_cal_bytes2, sizeof(humidity_cal_bytes2), 100);
    if(humidity_cal_result2 != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Humidity calibration read failed: %s", esp_err_to_name(humidity_cal_result2));
        return humidity_cal_result2; 
    }
    dig_H2 = static_cast<int16_t>((humidity_cal_bytes2[1] << 8) | humidity_cal_bytes2[0]);
    dig_H3 = humidity_cal_bytes2[2];
    dig_H4 = static_cast<int8_t>(humidity_cal_bytes2[3]) * 16 + (humidity_cal_bytes2[4] & 0x0F);
    dig_H5 = static_cast<int8_t>(humidity_cal_bytes2[5]) * 16 + (humidity_cal_bytes2[4] >> 4);
    dig_H6 = static_cast<int8_t>(humidity_cal_bytes2[6]);



   
 
   

    return ESP_OK;
}


BME280Readings BME280::read(){
    BME280Readings sample{};
     uint8_t ctrl_hum_write[] = {0xF2, 0b00000001};
    esp_err_t hum_result = i2c_master_transmit(_dev, ctrl_hum_write, sizeof(ctrl_hum_write), 100);
    if(hum_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "write failed: %s", esp_err_to_name(hum_result));
        sample.status = hum_result;
        return sample;
    }
    uint8_t ctrl_meas_write[] = {0xF4, 0b00100101}; // forced mode, temp and pressure};
    esp_err_t write_result = i2c_master_transmit(_dev, ctrl_meas_write, sizeof(ctrl_meas_write), 100);
    if(write_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "write failed: %s", esp_err_to_name(write_result));
        sample.status = write_result;
        return sample;
    } 
    //wait for measurement to complete
    vTaskDelay(pdMS_TO_TICKS(20));
    uint8_t data_reg = 0xF7;
    uint8_t data_bytes[8]{};
    esp_err_t data_result = i2c_master_transmit_receive(_dev, &data_reg, 1, data_bytes, sizeof(data_bytes), 100);
    if(data_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Data read failed: %s", esp_err_to_name(data_result));
        sample.status = data_result;
        return sample;
    }

    //temperature calculations
    uint32_t raw_temp = (static_cast<uint32_t>(data_bytes[3]) << 12) | (static_cast<uint32_t>(data_bytes[4]) << 4) | (static_cast<uint32_t>(data_bytes[5]) >> 4);
    double linear = (raw_temp / 16384.0 - dig_T1 / 1024.0) * dig_T2;
    double delta = raw_temp / 131072.0 - dig_T1 / 8192.0;
    double temperature_sum = linear + delta * delta * dig_T3;
    int32_t t_fine = static_cast<int32_t>(temperature_sum);
    double celsius = temperature_sum / 5120.0;
    //ESP_LOGI(BME280_TAG, "Temperature: %.2f C", celsius);
    sample.temperature_celsius = celsius;

    //pressure calculations
    uint32_t raw_pressure = (static_cast<uint32_t>(data_bytes[0]) << 12) | (static_cast<uint32_t>(data_bytes[1]) << 4 | (static_cast<uint32_t>(data_bytes[2]) >> 4));
    double pressure_temp = t_fine / 2.0 - 64000.0;
    double pressure_offset = pressure_temp * pressure_temp * dig_P6 / 32768.0;
    pressure_offset += pressure_temp * dig_P5 * 2.0;
    pressure_offset = (pressure_offset / 4.0) + (dig_P4 * 65536.0);
    double pressure_scale = (dig_P3 * pressure_temp * pressure_temp / 524288.0 + dig_P2 * pressure_temp) / 524288.0;
    pressure_scale = (1.0 + pressure_scale / 32768.0) * dig_P1;
    if(pressure_scale == 0.0)
    {
        ESP_LOGE(BME280_TAG, "Pressure scale is zero, cannot compute pressure.");
        sample.status = ESP_ERR_INVALID_RESPONSE;
        return sample;
    }
    double pressure_pa = (1048576.0 - raw_pressure - pressure_offset / 4096.0) * 6250.0 / pressure_scale;
    pressure_pa += (dig_P9 * pressure_pa * pressure_pa / 2147483648.0 + dig_P8 * pressure_pa / 32768.0 + dig_P7) / 16.0;
    //ESP_LOGI(BME280_TAG, "Pressure: %.2f Pa", pressure_pa);
    sample.pressure_pa = pressure_pa;

    //humidity calculations
    uint32_t raw_humidity = (static_cast<uint32_t>(data_bytes[6]) << 8) | static_cast<uint32_t>(data_bytes[7]);
    double humidity_temp = t_fine - 76800.0;
    double humidity_offset = dig_H4 * 64.0 + (dig_H5 / 16384.0) * humidity_temp;
    double humidity_gain = dig_H2 / 65536.0 * (1.0 + (dig_H6 / 67108864.0) * humidity_temp * (1.0 + (dig_H3 / 67108864.0) * humidity_temp));
    double humidity_rh = (raw_humidity - humidity_offset) * humidity_gain;
    humidity_rh *= (1.0 - dig_H1 * humidity_rh / 524288.0);
    if(humidity_rh > 100.0) 
    {
        humidity_rh = 100.0;
    }
    else if(humidity_rh < 0.0)
    {
        humidity_rh = 0.0;
    }
    //ESP_LOGI(BME280_TAG, "Humidity: %.2f %%", humidity_rh);
    sample.humidity_rh_percent = humidity_rh;
    sample.status = ESP_OK;
    _last_readings = sample;
    return sample;
}

