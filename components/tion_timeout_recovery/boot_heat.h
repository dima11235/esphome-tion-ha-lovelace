#pragma once

namespace tion_timeout_recovery {
// A template switch runs its command handlers even when ESPHome is only
// restoring its value. Never turn that default into a deferred heater command.
class BootHeat {
 public:
  void setup_done() { restoring_ = false; }
  bool command() {
    if (restoring_) return false;
    waiting_ = false;
    return true;
  }
  bool adopt(bool healthy, bool power, int speed, bool pending) {
    if (restoring_ || !waiting_) return false;
    if (pending || !power) {
      waiting_ = false;
      return false;
    }
    if (!healthy || speed <= 0) return false;
    waiting_ = false;
    return true;
  }
  bool waiting() const { return waiting_; }

 private:
  bool restoring_{true};
  bool waiting_{true};
};
}  // namespace tion_timeout_recovery
