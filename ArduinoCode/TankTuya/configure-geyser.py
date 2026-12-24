"""Create a private Geyser configuration from TinyTuya's local devices.json.
Only run after matching the new breaker by ID and testing its relay DP unloaded.
Never prints the local key or overwrites an existing configuration.
"""
import argparse
import ipaddress
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--devices", type=Path, default=Path.home() / "devices.json")
p.add_argument("--id", required=True, help="The new Geyser device ID from Smart Life")
p.add_argument("--ip", required=True, help="Geyser's verified LAN IPv4 address")
p.add_argument("--version", choices=["3.4", "3.5"], required=True)
p.add_argument("--dp", type=int, required=True, help="Verified boolean relay DP")
a = p.parse_args()
ip = ipaddress.IPv4Address(a.ip)
if not ip.is_private or str(ip) == "192.168.18.20" or ip.packed[-1] in (0,255):
    p.error("Use Geyser's own valid private LAN address, not Motor's.")
if not 1 <= a.dp <= 255:
    p.error("Invalid relay DP.")
devices = json.loads(a.devices.read_text(encoding="utf-8-sig"))
matches = [d for d in devices if isinstance(d, dict) and d.get("id") == a.id]
if len(matches) != 1:
    p.error("Geyser ID must be present exactly once in devices.json. Rerun TinyTuya wizard.")
key = matches[0].get("key", "")
if not isinstance(key, str) or len(key) != 16 or not key.isascii() or not key.isprintable():
    p.error("Missing or invalid local key.")
path = Path(__file__).with_name("geyser-secrets.h")
content = (
    "#pragma once\n#define ENABLE_GEYSER_CONTROL 1\n"
    + "constexpr uint8_t GEYSER_IP[4]={" + ",".join(map(str, ip.packed)) + "};\n"
    + "constexpr char GEYSER_LOCAL_KEY[]=" + json.dumps(key) + ";\n"
    + "constexpr auto GEYSER_PROTOCOL=TUYA_V" + a.version.replace(".", "") + ";\n"
    + 'constexpr char GEYSER_RELAY_DP[]="' + str(a.dp) + '";\n'
    + "constexpr unsigned GEYSER_MAX_RUN_SECONDS=60;\n"
    + "constexpr bool ALLOW_REMOTE_GEYSER=false;\n"
)
try:
    with path.open("x", encoding="utf-8") as f:
        f.write(content)
except FileExistsError:
    p.error("geyser-secrets.h already exists; inspect it privately before editing.")
print("Created private geyser-secrets.h (60-second bench limit; remote disabled).")
