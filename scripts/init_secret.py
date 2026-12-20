"""Generate a local per-device secret, never print its value."""

from pathlib import Path
import secrets

root = Path(__file__).resolve().parents[1]
directory = root / "secrets"
directory.mkdir(mode=0o700, exist_ok=True)
directory.chmod(0o700)
path = directory / "device-token"
try:
    with path.open("x") as out:
        out.write(secrets.token_hex(32) + "\n")
    path.chmod(0o600)
    print("DeskJockey: secrets/device-token erstellt (nicht im Terminal anzeigen).")
except FileExistsError:
    print("DeskJockey: vorhandenes Secret bleibt erhalten.")
