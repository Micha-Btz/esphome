#include "lilygo_t5_47_sensor.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

extern "C" {
#include "eink.h"
}

namespace esphome {
namespace lilygo_t5_47 {

static const char *const TAG = "lilygo_t5_47.sensor";

// GPIO 36 on the original ESP32 is ADC1 channel 0; the battery is measured
// through a 2:1 divider. The legacy driver used a 1100 mV reference with
// 11 dB attenuation and 12-bit samples; keep that scaling to preserve readings.
static constexpr int BATTERY_ADC_VREF_MV = 1100;

void LilygoT547Sensor::setup() {
  adc_oneshot_unit_init_cfg_t init_config = {};
  init_config.unit_id = ADC_UNIT_1;
  init_config.ulp_mode = ADC_ULP_MODE_DISABLE;
  esp_err_t err = adc_oneshot_new_unit(&init_config, &this->adc_handle_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to initialize ADC1 for battery voltage: %d", err);
    this->mark_failed(LOG_STR("ADC1 init failed"));
    return;
  }

  adc_oneshot_chan_cfg_t channel_config = {};
  // IDF 6 replaced ADC_ATTEN_DB_11 with ADC_ATTEN_DB_12 (same as ESPHome's "11db" mapping)
  channel_config.atten = ADC_ATTEN_DB_12;
  channel_config.bitwidth = ADC_BITWIDTH_12;
  err = adc_oneshot_config_channel(this->adc_handle_, ADC_CHANNEL_0, &channel_config);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to configure ADC1 channel 0 for battery voltage: %d", err);
    this->mark_failed(LOG_STR("ADC1 channel config failed"));
    return;
  }

  this->adc_initialized_ = true;
}

float LilygoT547Sensor::get_battery_voltage() {
  if (!this->adc_initialized_)
    return 0.0f;

  int raw = 0;
  if (adc_oneshot_read(this->adc_handle_, ADC_CHANNEL_0, &raw) != ESP_OK) {
    ESP_LOGW(TAG, "Failed to read battery voltage ADC");
    return 0.0f;
  }

  return ((float) raw / 4095.0f) * 2.0f * 3.3f * (BATTERY_ADC_VREF_MV / 1000.0f);
}

void LilygoT547Sensor::update() {
  eink_power_on();
  delay(20);
  this->publish_state(this->get_battery_voltage());
  eink_power_off();
}

float LilygoT547Sensor::get_setup_priority() const { return esphome::setup_priority::LATE; }

void LilygoT547Sensor::dump_config() {
  LOG_SENSOR("", "Battery Voltage Sensor", this);
  LOG_UPDATE_INTERVAL(this);
}

}  // namespace lilygo_t5_47
}  // namespace esphome
