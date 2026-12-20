"""Deterministic, synthetic shared bridge/firmware contract fixtures."""

import json, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "bridge"))
from app.models import Snapshot, Codex, Window, Credits, Resets, ResetItem

OUT = ROOT / "contracts/fixtures"


def write(name, s):
    (OUT / (name + ".json")).write_text(s.model_dump_json(indent=2) + "\n")


s = Snapshot(
    source="mock",
    account={"label": "Demo"},
    connection={"state": "ok", "fetched_at": 1797595200},
    codex=Codex(
        five_hour=Window(remaining_percent=87, reset_at=1797609600),
        weekly=Window(remaining_percent=41, reset_at=1797955200),
        credits=Credits(state="available", balance="125.50"),
        banked_resets=Resets(
            available_count=2,
            details_complete=True,
            next_known_expiry_at=1798048800,
            items=[
                ResetItem(title="Mock Reset", expires_at=1798048800),
                ResetItem(title="Mock Reset", expires_at=1798653600),
            ],
        ),
    ),
)
write("mock", s)
for name, state in [
    ("loading", "loading"),
    ("auth-required", "auth_required"),
    ("offline", "offline"),
]:
    write(name, Snapshot(source="mock", connection={"state": state}))
s.codex.five_hour.remaining_percent = 0.25
s.codex.weekly.remaining_percent = 0
s.codex.credits = Credits(state="unknown")
s.codex.banked_resets = Resets(available_count=25)
write("small-unknown", s)
s.codex.credits = Credits(
    state="available", balance="123456789012345678901234567890.1234567890"
)
s.codex.banked_resets = Resets(
    available_count=30,
    details_complete=False,
    next_known_expiry_at=1797595100,
    items=[
        ResetItem(
            title="Lang benanntes synthetisches Reset-Guthaben",
            expires_at=1797595100 + i * 3600,
        )
        for i in range(12)
    ],
)
write("bounded-details", s)
