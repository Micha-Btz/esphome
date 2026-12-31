#pragma once

#include "esp_adc/adc_oneshot.h"

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"

namespace esphome {
namespace lilygo_t5_47 {

class LilygoT547Sensor : public sensor::Sensor, public PollingComponent {
 public:
  void setup() override;
  void update() override;

  void dump_config() override;

  float get_setup_priority() const override;

  float get_battery_voltage();

 protected:
  bool adc_initialized_{false};
  adc_oneshot_unit_handle_t adc_handle_{nullptr};
};

}  // namespace lilygo_t5_47
}  // namespace esphome
