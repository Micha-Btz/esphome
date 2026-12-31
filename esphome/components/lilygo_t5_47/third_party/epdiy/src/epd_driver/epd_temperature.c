#include "esp_log.h"
#include "display_ops.h"

#ifdef CONFIG_EPD_BOARD_REVISION_LILYGO_T5_47
void epd_temperature_init() {}
float epd_ambient_temperature()
{
  ESP_LOGW("epd_temperature", "No ambient temperature sensor - returning 21C");
  return 21.0;
}
#else
#ifndef CONFIG_EPD_BOARD_REVISION_V6
#include "esp_idf_version.h"

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"

static adc_oneshot_unit_handle_t adc_handle;
static adc_cali_handle_t adc_cali_handle;
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcpp"
#include "driver/adc.h"
#include "esp_adc_cal.h"
#pragma GCC diagnostic pop

static const adc1_channel_t channel = ADC1_CHANNEL_7;
static esp_adc_cal_characteristics_t adc_chars;
#endif

/// Use GPIO 35 for boards v4 - v5
#define NUMBER_OF_SAMPLES 100

void epd_temperature_init()
{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  adc_oneshot_unit_init_cfg_t unit_config = {
      .unit_id = ADC_UNIT_1,
      .ulp_mode = ADC_ULP_MODE_DISABLE,
  };
  if (adc_oneshot_new_unit(&unit_config, &adc_handle) != ESP_OK)
  {
    ESP_LOGE("epd_temperature", "Failed to initialize ADC1");
    return;
  }

  adc_oneshot_chan_cfg_t chan_config = {
      .atten = ADC_ATTEN_DB_6,
      .bitwidth = ADC_BITWIDTH_12,
  };
  if (adc_oneshot_config_channel(adc_handle, ADC_CHANNEL_7, &chan_config) != ESP_OK)
  {
    ESP_LOGE("epd_temperature", "Failed to configure ADC1 channel 7");
    return;
  }

#if defined(ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED)
  adc_cali_line_fitting_config_t cali_config = {
      .unit_id = ADC_UNIT_1,
      .atten = ADC_ATTEN_DB_6,
      .bitwidth = ADC_BITWIDTH_12,
      .default_vref = 1100,
  };
  if (adc_cali_create_scheme_line_fitting(&cali_config, &adc_cali_handle) == ESP_OK)
  {
    ESP_LOGI("epd_temperature", "Characterized using Line Fitting Scheme\n");
  }
#elif defined(ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED)
  adc_cali_curve_fitting_config_t cali_config = {
      .unit_id = ADC_UNIT_1,
      .atten = ADC_ATTEN_DB_6,
      .bitwidth = ADC_BITWIDTH_12,
  };
  if (adc_cali_create_scheme_curve_fitting(&cali_config, &adc_cali_handle) == ESP_OK)
  {
    ESP_LOGI("epd_temperature", "Characterized using Curve Fitting Scheme\n");
  }
#endif
  if (adc_cali_handle == NULL)
  {
    ESP_LOGW("epd_temperature", "ADC calibration unavailable, using default Vref\n");
  }
#else
  esp_adc_cal_value_t val_type = esp_adc_cal_characterize(
      ADC_UNIT_1, ADC_ATTEN_DB_6, ADC_WIDTH_BIT_12, 1100, &adc_chars);
  if (val_type == ESP_ADC_CAL_VAL_EFUSE_TP)
  {
    ESP_LOGI("epd_temperature", "Characterized using Two Point Value\n");
  }
  else if (val_type == ESP_ADC_CAL_VAL_EFUSE_VREF)
  {
    ESP_LOGI("esp_temperature", "Characterized using eFuse Vref\n");
  }
  else
  {
    ESP_LOGI("esp_temperature", "Characterized using Default Vref\n");
  }
  adc1_config_width(ADC_WIDTH_BIT_12);
  adc1_config_channel_atten(channel, ADC_ATTEN_DB_6);
#endif
}

float epd_ambient_temperature()
{
  uint32_t value = 0;
  for (int i = 0; i < NUMBER_OF_SAMPLES; i++)
  {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    int raw = 0;
    if (adc_oneshot_read(adc_handle, ADC_CHANNEL_7, &raw) != ESP_OK)
    {
      return 21.0;
    }
    value += raw;
#else
    value += adc1_get_raw(channel);
#endif
  }
  value /= NUMBER_OF_SAMPLES;

  float voltage;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  int voltage_mv = 0;
  if (adc_cali_handle != NULL && adc_cali_raw_to_voltage(adc_cali_handle, value, &voltage_mv) == ESP_OK)
  {
    voltage = (float) voltage_mv;
  }
  else
  {
    voltage = ((float) value / 4095.0f) * 1100.0f;
  }
#else
  // voltage in mV
  voltage = esp_adc_cal_raw_to_voltage(value, &adc_chars);
#endif
  return (voltage - 500.0) / 10.0;
}
#elif defined(CONFIG_EPD_BOARD_REVISION_V6)

#include "tps65185.h"

void epd_temperature_init() {}

float epd_ambient_temperature()
{
  return tps_read_thermistor(EPDIY_I2C_PORT);
}

#endif
#endif
