#pragma once
// Global build flags also apply to Arduino's C translation units.
#ifdef __cplusplus
// Native ESP-IDF applies compiler options to SDK components too. Their include
// paths do not contain ESPHome, and they do not need this driver compatibility.
#if __has_include("esphome/core/alloc_helpers.h")
#include "esphome/core/alloc_helpers.h"
#endif
#endif
