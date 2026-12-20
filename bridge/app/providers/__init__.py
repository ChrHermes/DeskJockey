from typing import Protocol
from app.models import Snapshot


class Provider(Protocol):
    source: str

    async def fetch(self) -> Snapshot: ...
    async def close(self) -> None: ...


# Future calendar and deskjockey-agent providers remain separate from account data.
