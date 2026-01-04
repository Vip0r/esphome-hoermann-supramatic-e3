#pragma once

#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/cover/cover.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome {
namespace garage_door {

static const uint8_t SYNC_BYTE = 0x55;

enum hoermann_state_t : uint8_t {
  HOERMANN_STOPPED = 0,
  HOERMANN_OPEN,
  HOERMANN_CLOSED,
  HOERMANN_VENTING,
  HOERMANN_OPENING,
  HOERMANN_CLOSING,
  HOERMANN_ERROR,
  HOERMANN_UNKNOWN
};

enum hoermann_action_t : uint8_t {
  ACTION_STOP = 0,
  ACTION_OPEN,
  ACTION_CLOSE,
  ACTION_VENTING,
  ACTION_TOGGLE_LIGHT,
  ACTION_NONE
};

class GarageDoorCover;

class GarageDoorVentingSwitch : public switch_::Switch {
 public:
  void set_parent(GarageDoorCover *parent) { parent_ = parent; }

 protected:
  void write_state(bool state) override;
  GarageDoorCover *parent_{nullptr};
};

class GarageDoorLightSwitch : public switch_::Switch {
 public:
  void set_parent(GarageDoorCover *parent) { parent_ = parent; }

 protected:
  void write_state(bool state) override;
  GarageDoorCover *parent_{nullptr};
};

class GarageDoorCover : public cover::Cover, public Component, public uart::UARTDevice {
 public:
  // IMPORTANT for ESPHome 2025.12 cover.new_cover(): must be default-constructible.
  GarageDoorCover() : uart::UARTDevice() {}

  // Optional convenience constructor (not used by codegen, but fine to keep)
  explicit GarageDoorCover(uart::UARTComponent *parent) : uart::UARTDevice(parent) {}

  // Setters called from codegen
  void set_state_text_sensor(text_sensor::TextSensor *ts) { state_text_sensor_ = ts; }
  void set_venting_switch(GarageDoorVentingSwitch *sw) { venting_switch_ = sw; }
  void set_light_switch(GarageDoorLightSwitch *sw) { light_switch_ = sw; }

  // Component lifecycle
  void setup() override;
  void loop() override;

  // Cover interface
  cover::CoverTraits get_traits() override;
  void control(const cover::CoverCall &call) override;

  // Actions (used by cover + switches)
  void action_open();
  void action_close();
  void action_stop();
  void action_venting();
  void action_toggle_light();

 protected:
  bool read_rs232_();
  void parse_input_();
  void send_command_();
  uint8_t calc_checksum_(const uint8_t *p_data, uint8_t length) const;

  void publish_state_if_changed_();
  void publish_to_entities_();

  hoermann_state_t actual_state_{HOERMANN_UNKNOWN};
  hoermann_state_t last_published_state_{HOERMANN_UNKNOWN};
  hoermann_action_t pending_action_{ACTION_NONE};

  uint8_t rx_buffer_[16]{0};
  uint8_t tx_buffer_[16]{0};

  text_sensor::TextSensor *state_text_sensor_{nullptr};
  GarageDoorVentingSwitch *venting_switch_{nullptr};
  GarageDoorLightSwitch *light_switch_{nullptr};

  static const char *const TAG;
};

}  // namespace garage_door
}  // namespace esphome
