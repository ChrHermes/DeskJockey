import json
from pathlib import Path
import pytest
import jsonschema
from fastapi.testclient import TestClient
from app.main import create_app
from app.models import Snapshot
from app.providers.mock import MockProvider
from app.providers.codex import AuthRequired
from app.service import Cache

ROOT = Path(__file__).resolve().parents[2]
TOKEN = "test-device-secret-at-least-32-characters"


def test_shared_contract():
    schema = json.loads((ROOT / "contracts/snapshot-v1.schema.json").read_text())
    for path in (ROOT / "contracts/fixtures").glob("*.json"):
        raw = json.loads(path.read_text())
        jsonschema.validate(raw, schema)
        assert len(Snapshot.model_validate(raw).model_dump_json().encode()) <= 8192
    with pytest.raises(Exception):
        Snapshot(source="live", schema_version=2)


def test_auth_refresh_and_health():
    app = create_app(MockProvider(), [TOKEN])
    with TestClient(app) as c:
        assert c.get("/healthz").json() == {"status": "ok"}
        assert c.get("/api/v1/snapshot").status_code == 401
        assert (
            c.get(
                "/api/v1/snapshot", headers={"Authorization": "Bearer wrong"}
            ).status_code
            == 401
        )
        h = {"Authorization": "Bearer " + TOKEN}
        r = c.get("/api/v1/snapshot", headers=h)
        assert r.status_code == 200 and r.json()["source"] == "mock"
        assert TOKEN not in r.text and "NEVER-EXPOSE" not in r.text
        assert r.headers["cache-control"] == "no-store"
        assert c.post("/api/v1/refresh", headers=h).status_code == 202
        assert c.post("/api/v1/refresh", headers=h).status_code == 429
        assert c.post("/api/v1/login", headers=h).status_code == 404


def test_secure_default():
    with pytest.raises(ValueError):
        create_app(MockProvider(), [])


async def test_cache_age_offline_and_auth():
    provider = MockProvider()
    cache = Cache(provider, clock=lambda: 1797595200)
    await cache.once()
    cached = cache.snapshot.connection.fetched_at
    cache.clock = lambda: cached + 301
    assert cache.read().connection.state == "stale"

    async def broken():
        raise OSError("secret not for logs")

    provider.fetch = broken
    with pytest.raises(OSError):
        await cache.once()
    assert cache.read().connection.fetched_at == cached
    assert cache.read().codex is not None

    async def reauth():
        raise AuthRequired()

    provider.fetch = reauth
    await cache.once()
    assert (
        cache.read().codex is None and cache.read().connection.state == "auth_required"
    )


async def test_no_parallel_fetch():
    import asyncio

    provider = MockProvider()
    cache = Cache(provider)
    running = 0
    maximum = 0
    original = provider.fetch

    async def slow():
        nonlocal running, maximum
        running += 1
        maximum = max(running, maximum)
        await asyncio.sleep(0.01)
        result = await original()
        running -= 1
        return result

    provider.fetch = slow
    await asyncio.gather(cache.once(), cache.once())
    assert maximum == 1


async def test_expiry_refresh_is_coalesced_count_authoritative():
    p = MockProvider()
    c = Cache(p)
    await c.once()
    stamp = c.snapshot.codex.banked_resets.next_known_expiry_at
    c.clock = lambda: stamp + 1
    c.check_expiry()
    assert c.event.is_set()
    c.event.clear()
    c.check_expiry()
    assert not c.event.is_set()
    assert c.read().codex.banked_resets.available_count == 2


async def test_logout_marker_invalidates_immediately(tmp_path):
    from app.providers.codex import CodexProvider
    from app.providers.rpc import Rpc
    from app.models import Snapshot

    p = CodexProvider(Rpc("unused", tmp_path))
    c = Cache(p)
    c.snapshot = Snapshot.model_validate_json(
        (ROOT / "contracts/fixtures/mock.json").read_text()
    )
    c.snapshot.source = "live"
    (tmp_path / "deskjockey-auth-revision").touch()
    assert c.read().codex is None and c.event.is_set()
    (tmp_path / "deskjockey-auth-busy").touch()
    with pytest.raises(AuthRequired):
        await p.fetch()


async def test_notification_cache_isolation(tmp_path):
    import asyncio
    from app.providers.rpc import Rpc

    p = MockProvider()
    p.rpc = Rpc("unused", tmp_path)
    c = Cache(p)
    await c.once()
    task = asyncio.create_task(c.notifications())
    await p.rpc.notifications.put({"method": "account/updated"})
    await asyncio.sleep(0)
    assert c.snapshot.codex is None
    assert c.event.is_set()
    task.cancel()
    try:
        await task
    except asyncio.CancelledError:
        pass


async def test_rpc_provider_api_end_to_end_and_logout(tmp_path, caplog):
    from app.providers.codex import CodexProvider
    from app.providers.rpc import Rpc

    provider = CodexProvider(
        Rpc(str(Path(__file__).with_name("fake_codex.py")), tmp_path), "Desk Work"
    )
    cache = Cache(provider)
    try:
        await cache.once()
        s = cache.read()
        assert s.source == "live"  # synthetic RPC, tests ONLY; never real account data
        assert s.codex.five_hour.remaining_percent == 87
        assert s.codex.weekly.remaining_percent == 41
        assert s.codex.credits.balance == "125.50"
        assert s.codex.banked_resets.available_count == 1
        assert s.account.label == "Desk Work"
        assert "NEVER-EXPOSE" not in s.model_dump_json()
        assert "SECRET" not in caplog.text and "NEVER-EXPOSE" not in caplog.text
        await provider.rpc.call("account/logout")
        await cache.once()
        assert cache.read().connection.state == "auth_required"
        assert cache.read().codex is None
    finally:
        await cache.close()


async def test_payload_bounds_and_dto_validation():
    from app.models import Snapshot, Codex, Resets, ResetItem

    s = Snapshot(
        source="mock",
        account={"label": "ü" * 32},
        codex=Codex(
            banked_resets=Resets(
                available_count=99,
                items=[ResetItem(title="ü" * 64, expires_at=1) for i in range(12)],
            )
        ),
    )
    assert len(s.model_dump_json().encode()) <= 8192
    with pytest.raises(Exception):
        Resets(available_count=-1)
    with pytest.raises(Exception):
        Resets(items=[ResetItem() for i in range(13)])
    with pytest.raises(Exception):
        Snapshot(source="live", account={"label": "x" * 33})
