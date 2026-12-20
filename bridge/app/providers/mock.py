import time
from app.models import Snapshot, Codex, Window, Credits, Resets, ResetItem, Connection


class MockProvider:
    source = "mock"

    def __init__(self, label="Arbeit"):
        self.label = label

    async def fetch(self):
        now = int(time.time())
        return Snapshot(
            source="mock",
            account={"label": self.label},
            connection=Connection(state="ok", fetched_at=now),
            codex=Codex(
                five_hour=Window(remaining_percent=87, reset_at=now + 14400),
                weekly=Window(remaining_percent=41, reset_at=now + 360000),
                credits=Credits(state="available", balance="125.50"),
                banked_resets=Resets(
                    available_count=2,
                    details_complete=True,
                    next_known_expiry_at=now + 453600,
                    items=[
                        ResetItem(title="Mock Reset", expires_at=now + 453600),
                        ResetItem(title="Mock Reset", expires_at=now + 1058400),
                    ],
                ),
            ),
        )

    async def close(self):
        pass
