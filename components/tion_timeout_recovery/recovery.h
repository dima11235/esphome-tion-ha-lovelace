#pragma once
#include <cmath>
#include <cstdint>
#include "boot_heat.h"

namespace tion_timeout_recovery {
struct Mode {
  float min_speed{}, max_speed{}, co2{}, temperature{};
  bool heat{}, silent{}, intake{};
  int speed{};

  bool valid() const {
    return std::isfinite(min_speed) && std::isfinite(max_speed) &&
           std::isfinite(co2) && std::isfinite(temperature) &&
           min_speed >= 1 && max_speed >= min_speed && max_speed <= 6 &&
           co2 >= 400 && co2 <= 1200 && temperature >= 0 && temperature <= 30 &&
           speed >= 1 && speed <= 6;
  }
  bool same_settings(const Mode &other) const {
    // The instantaneous PID speed may change without a new desired mode.
    return min_speed == other.min_speed && max_speed == other.max_speed &&
           co2 == other.co2 && temperature == other.temperature &&
           heat == other.heat && silent == other.silent && intake == other.intake;
  }
};

enum class Result { NONE, CONFIRMED, CANCELLED, FAILED };

class Recovery {
 public:
  static constexpr uint32_t WINDOW_MS = 45000;
  static constexpr uint32_t CONFIRM_MS = 45000;
  static constexpr uint32_t COOLDOWN_MS = 3600000;

  void begin(uint32_t now, bool persisted_cooldown) {
    cancel();
    seen_running_ = false;
    cooldown_ = persisted_cooldown;
    attempted_at_ = now;
  }
  bool cooling(uint32_t now) {
    if (cooldown_ && elapsed(now, attempted_at_) >= COOLDOWN_MS) cooldown_ = false;
    return cooldown_;
  }
  void timeout(uint32_t now, bool eligible, const Mode &mode) {
    if (pending_) return;  // A second timeout cannot extend the attempt.
    if (!eligible || !seen_running_ || !mode.valid() || cooling(now)) {
      armed_ = false;
      return;
    }
    if (!armed_) { fault_at_ = now; saved_ = mode; armed_ = true; }
  }
  // Called for EVERY valid running API response, even if climate has not
  // published a state change. A successful response consumes the fault token.
  Result running(uint32_t now, const Mode &mode, bool healthy,
                 bool reported_heat, float reported_temperature) {
    (void) now;
    seen_running_ = healthy;
    armed_ = false;
    if (!pending_) return Result::NONE;
    if (!saved_.same_settings(mode)) { cancel(); return Result::CANCELLED; }
    if (healthy && reported_heat == saved_.heat && reported_temperature == saved_.temperature) {
      pending_ = false;
      return Result::CONFIRMED;
    }
    // The interval owns failure handling; do not consume FAILED in a raw
    // callback whose caller only handles confirmation/cancellation.
    return Result::NONE;
  }
  bool off(uint32_t now, const Mode &mode, bool healthy) {
    if (pending_) return false;
    bool accept = armed_ && elapsed(now, fault_at_) <= WINDOW_MS &&
                  healthy && mode.valid() && saved_.same_settings(mode) && !cooling(now);
    armed_ = false;
    seen_running_ = false;
    if (!accept) return false;
    pending_ = true;
    cooldown_ = true;
    attempted_at_ = now;
    return true;
  }
  Result poll(uint32_t now, const Mode &mode) {
    if (armed_ && elapsed(now, fault_at_) > WINDOW_MS) armed_ = false;
    if (!pending_) return Result::NONE;
    if (!saved_.same_settings(mode)) { cancel(); return Result::CANCELLED; }
    if (elapsed(now, attempted_at_) >= CONFIRM_MS) {
      pending_ = false;
      return Result::FAILED;
    }
    return Result::NONE;
  }
  bool cancel() {
    bool active = armed_ || pending_;
    armed_ = pending_ = false;
    return active;
  }
  bool pending() const { return pending_; }
  int restore_speed() const {
    if (saved_.silent) return 1;
    int lo = static_cast<int>(saved_.min_speed), hi = static_cast<int>(saved_.max_speed);
    return saved_.speed < lo ? lo : saved_.speed > hi ? hi : saved_.speed;
  }

 private:
  // Unsigned subtraction keeps windows/cooldowns correct across millis wrap.
  static uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }
  bool armed_{}, pending_{}, seen_running_{}, cooldown_{};
  uint32_t fault_at_{}, attempted_at_{};
  Mode saved_{};
};
}  // namespace tion_timeout_recovery
