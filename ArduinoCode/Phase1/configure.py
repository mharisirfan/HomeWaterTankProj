"""Optional local setup. Uses only the Python standard library."""
from getpass import getpass
import json
from pathlib import Path
import secrets

ROOT = Path(__file__).resolve().parent
BOARDS = ("TankSensor", "PumpController")


def main():
    targets = [ROOT / board / "secrets.h" for board in BOARDS]
    if any(path.exists() for path in targets):
        raise SystemExit("Existing secrets.h found. Edit it directly, or back up both files before regenerating.")
    ssid = input("Home 2.4 GHz Wi-Fi name: ")
    wifi = getpass("Wi-Fi password: ")
    password = getpass("Choose a separate dashboard password (12-60 printable ASCII characters): ")
    if not 1 <= len(ssid.encode()) <= 32 or len(wifi.encode()) > 64:
        raise SystemExit("Check Wi-Fi name and password lengths.")
    if not (12 <= len(password) <= 60 and password.isascii() and password.isprintable() and password != wifi):
        raise SystemExit("Choose a separate 12-60 character printable ASCII password.")
    if getpass("Repeat dashboard password: ") != password:
        raise SystemExit("Passwords differ.")
    values = dict(STASSID=ssid, STAPSK=wifi, SENSOR_KEY=secrets.token_hex(24), DASHBOARD_PASSWORD=password)
    for target in targets:
        lines = target.with_name("secrets.example.h").read_text(encoding="utf8").splitlines()
        with target.open("x", encoding="utf8") as out:
            for line in lines:
                parts = line.split(maxsplit=2)
                if len(parts)==3 and parts[0]=="#define" and parts[1] in values:
                    line = "#define " + parts[1] + " " + json.dumps(values[parts[1]], ensure_ascii=False)
                print(line, file=out)
    print("Created both secrets.h files. Keep them private. Login name is tank. Simulation is enabled.")


if __name__ == "__main__":
    main()
