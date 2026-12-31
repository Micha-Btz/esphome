"""LilyGo T5 4.7" e-paper (ED047TC1) support for ESPHome 2026.12+ / ESP-IDF 6."""

from pathlib import Path

import esphome.codegen as cg

DOMAIN = "lilygo_t5_47"

lilygo_t5_47_ns = cg.esphome_ns.namespace("lilygo_t5_47")

_LIB_DIR = Path(__file__).resolve().parent / "third_party"


def add_epdiy_library() -> None:
    """Register the vendored, IDF 6 compatible epdiy driver and monochrome wrapper.

    Both libraries are local file:// libraries so the component is self-contained
    and does not depend on external repositories or their legacy IDF APIs.
    """
    cg.add_library(f"file://{_LIB_DIR / 'epdiy'}", None)
    cg.add_library(f"file://{_LIB_DIR / 'epdiy_monochrome'}", None)

    # epdiy still compiles the legacy I2C driver files (unused on the
    # LILYGO_T5_47 board). Silence the IDF 6 end-of-life warning for them.
    cg.add_build_flag("-DCONFIG_I2C_SUPPRESS_DEPRECATE_WARN=1")
