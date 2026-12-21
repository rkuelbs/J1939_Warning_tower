"""Audit the selected components, final ELF and application source."""
import json
import pathlib
import re
import subprocess
import sys

build = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build")
project = json.loads((build / "project_description.json").read_text())
forbidden = {"esp_wifi", "bt", "esp_coex", "esp_phy", "wifi_provisioning", "esp_now"}
found = forbidden.intersection(project["build_components"])
if found:
    sys.exit(f"Wireless components selected: {found}")
symbols = subprocess.check_output(
    ["xtensa-esp32-elf-nm", "-C", str(build / "hpu.elf")], text=True
)
sources = "\n".join(p.read_text() for p in pathlib.Path("main").rglob("*")
                    if p.suffix in {".cpp", ".c", ".h", ".hpp"})
bad = re.findall(r"\b(?:esp_wifi_|esp_now_|esp_bt_|esp_ble_|esp_bluedroid_|"
                 r"nimble_port_|wifi_prov_|twai_node_transmit|twai_transmit)\w*",
                 sources + "\n" + symbols)
if bad:
    sys.exit(f"Prohibited references: {set(bad)}")
print("PASS: no prohibited components, radio entry points or TWAI transmit calls")
