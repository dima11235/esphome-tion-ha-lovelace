"""Firmware-only policy for OFF immediately following a missing Tion reply."""
import esphome.codegen as cg
import esphome.config_validation as cv

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    cg.add_global(cg.RawStatement('#include "esphome/components/tion_timeout_recovery/recovery.h"'))
    # Tion's upstream driver still includes helpers.h for functions moved here
    # in ESPHome 2026.11. This also covers nodes without the wire-debug package.
    cg.add_build_flag('-include esphome/components/tion_timeout_recovery/compat.h')
