"""PlatformIO espota upload: load the private password once, from ota-secrets.h."""
from pathlib import Path
import re
from SCons.Script import COMMAND_LINE_TARGETS, Import

Import("env")

if "upload" in COMMAND_LINE_TARGETS:
    path = Path(env.subst("$PROJECT_DIR")) / "ota-secrets.h"
    if not path.is_file():
        raise RuntimeError("Missing private ota-secrets.h; follow the OTA README.")
    content = path.read_text(encoding="utf-8")
    match = re.search(r'(?m)^\s*constexpr\s+char\s+OTA_PASSWORD\s*\[\s*\]\s*=\s*"([0-9a-fA-F]{32,64})"\s*;', content)
    if not match or not re.search(r"(?m)^\s*#define\s+ENABLE_TANK_OTA\s+1\b", content):
        raise RuntimeError("Enable OTA and set a private 32-64 hex-character password.")
    # espota.py's debug mode prints its options, including the password.
    # Do not use verbose upload logs or share the command line/process listing.
    flags = [flag for flag in env.get("UPLOADERFLAGS", []) if flag not in ("--debug", "-d")]
    env.Replace(UPLOADERFLAGS=flags + ["--auth=" + match.group(1)])
