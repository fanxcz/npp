"""Board identification and partition-safe device information."""
import re
from dataclasses import dataclass

CHIPS = ("esp32s3", "esp32s2", "esp32c3", "esp32c6", "esp32")


@dataclass(frozen=True)
class ChipInfo:
    chip: str
    revision: str = ""
    flash: str = ""
    psram: str = ""
    mac: str = ""


def parse_probe(output):
    # Do not interpret unsupported ESP32-C5/H2/P4 as classic ESP32.
    match = re.search(
        r"(?:Chip type:\s*|Chip is\s+)(ESP32(?:-[A-Z0-9]+)?)\b",
        output, re.I,
    )
    if not match:
        return None
    chip = match[1].lower().replace("-", "")
    if chip not in CHIPS:
        # Classic variants include ESP32-D0WD and ESP32-PICO.
        if chip.startswith(("esp32d0", "esp32pico", "esp32u4", "esp32s0")):
            chip = "esp32"
        else:
            return None

    def first(pattern):
        value = re.search(pattern, output, re.I)
        return value[1].strip() if value else ""

    return ChipInfo(
        chip,
        first(r"revision\s+(v?[\d.]+)"),
        first(r"Detected flash size:\s*([0-9]+\s*(?:MB|KB))")
        or first(r"Embedded Flash\s+([0-9]+\s*(?:MB|KB))"),
        first(r"Embedded PSRAM\s+([0-9]+\s*(?:MB|KB))"),
        first(r"(?:^|\n)MAC:\s*([0-9a-f:]{17})"),
    )


def board_description(info):
    if not info:
        return "Chip not verified"
    parts = [info.chip.upper().replace("ESP32", "ESP32-", 1).rstrip("-")]
    if info.chip == "esp32s3" and info.flash.replace(" ", "") == "4MB" and info.psram.replace(" ", "") == "2MB":
        parts.append("SuperMini-compatible (4 MB / 2 MB)")
    if info.revision:
        parts.append("rev " + info.revision)
    if info.flash:
        parts.append("Flash " + info.flash)
    if info.psram:
        parts.append("PSRAM " + info.psram)
    return " · ".join(parts)


def usb_candidates(ports):
    """Prefer a unique native Espressif USB serial device, not a random COM port."""
    native = [p[0] for p in ports if p[2]]
    return native[0] if len(native) == 1 else ""
