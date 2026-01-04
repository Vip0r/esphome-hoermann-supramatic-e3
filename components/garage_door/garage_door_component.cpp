#include "garage_door_component.h"

namespace esphome {
namespace garage_door {

const char *const GarageDoorCover::TAG = "garage_door";

static const char *state_to_string(hoermann_state_t st) {
  switch (st) {
    case HOERMANN_OPEN:
      return "open";
    case HOERMANN_CLOSED:
      return "closed";
    case HOERMANN_VENTING:
      return "venting";
    case HOERMANN_OPENING:
      return "opening";
    case HOERMANN_CLOSING:
      return "closing";
    case HOERMANN_ERROR:
      return "error";
    case HOERMANN_STOPPED:
      return "stopped";
    default:
      return "unknown";
  }
}

void GarageDoorCover::setup() {
  ESP_LOGCONFIG(TAG, "GarageDoor setup");
}

void GarageDoorCover::loop() {
  if (read_rs232_()) {
    parse_input_();
  }

  if (pending_action_ != ACTION_NONE) {
    send_command_();
    pending_action_ = ACTION_NONE;
  }

  publish_state_if_changed_();
}

cover::CoverTraits GarageDoorCover::get_traits() {
  cover::CoverTraits traits;
  traits.set_is_assumed_state(false);

  // In ESPHome 2025.12, open/close intent is expressed primarily via a target position (0.0/1.0).
  // We treat it as binary, but we still declare supports_position=true so calls work reliably.
  traits.set_supports_position(true);
  traits.set_supports_stop(true);
  return traits;
}

void GarageDoorCover::control(const cover::CoverCall &call) {
  // Stop is explicit
  if (call.get_stop()) {
    this->action_stop();
    return;
  }

  // Some frontends may send toggle
  if (call.get_toggle().has_value() && *call.get_toggle()) {
    // Simple toggle behavior based on last known state
    if (this->actual_state_ == HOERMANN_OPEN || this->actual_state_ == HOERMANN_OPENING) {
      this->action_close();
    } else {
      this->action_open();
    }
    return;
  }

  // Open/close is represented as a target position (0.0 closed, 1.0 open)
  if (call.get_position().has_value()) {
    const float pos = *call.get_position();
    if (pos >= 0.5f) {
      this->action_open();
    } else {
      this->action_close();
    }
    return;
  }

  // Tilt not supported; ignore if provided
  if (call.get_tilt().has_value()) {
    return;
  }
}

/* Actions */
void GarageDoorCover::action_open() { pending_action_ = ACTION_OPEN; }
void GarageDoorCover::action_close() { pending_action_ = ACTION_CLOSE; }
void GarageDoorCover::action_stop() { pending_action_ = ACTION_STOP; }
void GarageDoorCover::action_venting() { pending_action_ = ACTION_VENTING; }
void GarageDoorCover::action_toggle_light() { pending_action_ = ACTION_TOGGLE_LIGHT; }

/* UART protocol */
bool GarageDoorCover::read_rs232_() {
  static uint8_t counter = 0;
  static uint8_t len = 0;

  while (available() > 0) {
    const auto data = static_cast<uint8_t>(read());

    if ((data == SYNC_BYTE) && (counter == 0)) {
      rx_buffer_[counter++] = data;
      len = 0;
      continue;
    }

    if (counter == 0) {
      // ignore until sync
      continue;
    }

    rx_buffer_[counter++] = data;

    if (counter == 3) {
      // length byte (your original logic)
      if (data < 16) {
        len = data + 4;  // SYNC + CMD + LEN + ... + CHK
      } else {
        counter = 0;
      }
      continue;
    }

    if (len != 0 && counter == len) {
      if (calc_checksum_(rx_buffer_, len - 1) == data) {
        counter = 0;
        return true;
      }
      counter = 0;
    }
  }

  return false;
}

void GarageDoorCover::parse_input_() {
  if (rx_buffer_[1] != 0x00) return;
  if (rx_buffer_[2] != 0x02) return;

  const uint8_t st = rx_buffer_[3];

  if ((st & 0x01) == 0x01) {
    actual_state_ = HOERMANN_OPEN;
  } else if ((st & 0x02) == 0x02) {
    actual_state_ = HOERMANN_CLOSED;
  } else if ((st & 0x80) == 0x80) {
    actual_state_ = HOERMANN_VENTING;
  } else if ((st & 0x60) == 0x40) {
    actual_state_ = HOERMANN_OPENING;
  } else if ((st & 0x60) == 0x60) {
    actual_state_ = HOERMANN_CLOSING;
  } else if ((st & 0x10) == 0x10) {
    actual_state_ = HOERMANN_ERROR;
  } else {
    actual_state_ = HOERMANN_STOPPED;
  }
}

void GarageDoorCover::send_command_() {
  tx_buffer_[0] = 0x55;
  tx_buffer_[1] = 0x01;
  tx_buffer_[2] = 0x01;
  tx_buffer_[3] = static_cast<uint8_t>(pending_action_);
  tx_buffer_[4] = tx_buffer_[0] + tx_buffer_[1] + tx_buffer_[2] + tx_buffer_[3];

  write_array(tx_buffer_, 5);
}

uint8_t GarageDoorCover::calc_checksum_(const uint8_t *p_data, uint8_t length) const {
  uint8_t crc = 0;
  for (uint8_t i = 0; i < length; i++) crc += p_data[i];
  return crc;
}

/* Publish to HA / ESPHome */
void GarageDoorCover::publish_state_if_changed_() {
  if (actual_state_ == last_published_state_) return;
  last_published_state_ = actual_state_;
  publish_to_entities_();
}

void GarageDoorCover::publish_to_entities_() {
  ESP_LOGD(TAG, "State: %s", state_to_string(actual_state_));

  if (state_text_sensor_ != nullptr) {
    state_text_sensor_->publish_state(state_to_string(actual_state_));
  }

  // Map protocol states to Cover fields
  switch (actual_state_) {
    case HOERMANN_OPEN:
      this->position = cover::COVER_OPEN;
      this->current_operation = cover::COVER_OPERATION_IDLE;
      break;
    case HOERMANN_CLOSED:
      this->position = cover::COVER_CLOSED;
      this->current_operation = cover::COVER_OPERATION_IDLE;
      break;
    case HOERMANN_OPENING:
      this->current_operation = cover::COVER_OPERATION_OPENING;
      // position unknown during travel; leave as-is
      break;
    case HOERMANN_CLOSING:
      this->current_operation = cover::COVER_OPERATION_CLOSING;
      // position unknown during travel; leave as-is
      break;
    default:
      this->current_operation = cover::COVER_OPERATION_IDLE;
      // keep last known position
      break;
  }

  this->publish_state();
}

/* Switches */
void GarageDoorVentingSwitch::write_state(bool state) {
  if (parent_ == nullptr) return;

  if (state) {
    parent_->action_venting();
  } else {
    parent_->action_close();
  }
  this->publish_state(state);
}

void GarageDoorLightSwitch::write_state(bool state) {
  if (parent_ == nullptr) return;

  if (state) {
    parent_->action_toggle_light();
  }
  this->publish_state(state);
}

}  // namespace garage_door
}  // namespace esphome
