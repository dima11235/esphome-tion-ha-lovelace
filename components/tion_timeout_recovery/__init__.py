"""Firmware-only policy for OFF immediately following a missing Tion reply."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import CORE

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    cg.add_global(cg.RawStatement('#include "esphome/components/tion_timeout_recovery/recovery.h"'))
    # Tion's upstream driver still includes helpers.h for functions moved here
    # in ESPHome 2026.11. This also covers nodes without the wire-debug package.
    header = 'esphome/components/tion_timeout_recovery/compat.h'
    if CORE.is_esp32:
        # Native ESP-IDF accepts -D/-W/-Wl compiler flags. -Wp forwards the
        # include to GCC's preprocessor; an absolute path also works for SDK TUs.
        cg.add_build_flag(f'-Wp,-include,{CORE.relative_src_path(header)}')
    else:
        cg.add_build_flag(f'-include {header}')
