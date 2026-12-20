"""Read-only smoke test. Never prints the individual device secret."""

import json, os, urllib.request, urllib.error
from pathlib import Path

url = os.getenv("DJ_LOCAL_URL", "http://127.0.0.1:8742")
token = (
    Path(
        os.getenv(
            "DJ_TOKEN_FILE",
            str(Path(__file__).resolve().parents[1] / "secrets/device-token"),
        )
    )
    .read_text()
    .splitlines()[0]
)
assert json.load(urllib.request.urlopen(url + "/healthz", timeout=5)) == {
    "status": "ok"
}
try:
    urllib.request.urlopen(url + "/api/v1/snapshot", timeout=5)
except urllib.error.HTTPError as error:
    assert error.code == 401
else:
    raise SystemExit("Unauthenticated request unexpectedly accepted")
request = urllib.request.Request(
    url + "/api/v1/snapshot", headers={"Authorization": "Bearer " + token}
)
snapshot = json.load(urllib.request.urlopen(request, timeout=5))
assert snapshot["schema_version"] == 1
print(
    "DeskJockey:",
    snapshot["source"],
    snapshot["connection"]["state"],
    "| Health/Auth/Snapshot OK",
)
