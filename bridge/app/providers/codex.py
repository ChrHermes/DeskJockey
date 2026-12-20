import json
import time
from pathlib import Path
import jsonschema
from app.models import Snapshot, Account, Connection
from app.providers.mapping import map_limits
from app.providers.rpc import RpcError

SCHEMA = (
    Path(__file__).resolve().parents[3]
    / "contracts"
    / "upstream"
    / "v2"
    / "GetAccountRateLimitsResponse.json"
)
# In source checkout contracts live one directory above bridge.
if not SCHEMA.exists():
    SCHEMA = (
        Path(__file__).resolve().parents[4]
        / "contracts"
        / "upstream"
        / "v2"
        / "GetAccountRateLimitsResponse.json"
    )


class AuthRequired(Exception):
    pass


class CodexProvider:
    source = "live"

    def __init__(self, rpc, label="Arbeit"):
        self.rpc, self.label = rpc, label
        self.schema = json.loads(SCHEMA.read_text())
        self.revision = self.auth_revision()

    def auth_revision(self):
        marker = self.rpc.home / "deskjockey-auth-revision"
        return marker.stat().st_mtime_ns if marker.exists() else 0

    def auth_changed(self):
        return self.auth_revision() != self.revision

    async def fetch(self):
        if (self.rpc.home / "deskjockey-auth-busy").exists():
            raise AuthRequired()
        if self.auth_changed():
            await self.rpc.close()
            self.revision = self.auth_revision()
        await self.rpc.start()
        try:
            account = (
                await self.rpc.call("account/read", {"refreshToken": False})
            ).get("account")
            if not account or account.get("type") != "chatgpt":
                raise AuthRequired()
            raw = await self.rpc.call("account/rateLimits/read")
            jsonschema.validate(raw, self.schema)
            return Snapshot(
                source="live",
                account=Account(label=self.label, plan=account.get("planType")),
                connection=Connection(state="ok", fetched_at=int(time.time())),
                codex=map_limits(raw),
            )
        except RpcError as e:
            if e.code in (401, 403, -32001):
                raise AuthRequired() from None
            raise

    async def close(self):
        await self.rpc.close()
