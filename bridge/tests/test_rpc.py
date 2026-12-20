import asyncio
from pathlib import Path
import pytest
from app.providers.rpc import Rpc, RpcError

FAKE = str(Path(__file__).with_name("fake_codex.py"))


async def test_initialize_notification_and_allowlist(tmp_path):
    rpc = Rpc(FAKE, tmp_path, timeout=0.3)
    try:
        await rpc.start()
        assert await rpc.call("account/read", {"test": "notify"})
        assert (await asyncio.wait_for(rpc.notifications.get(), 1))[
            "method"
        ] == "account/rateLimits/updated"
        with pytest.raises(ValueError):
            await rpc.call("account/rateLimits/reset")
        with pytest.raises(ValueError):
            await rpc.call("thread/start")
        assert tmp_path.stat().st_mode & 0o777 == 0o700
    finally:
        await rpc.close()


@pytest.mark.parametrize(
    "kind,exception",
    [
        ("timeout", TimeoutError),
        ("malformed", ConnectionError),
        ("die", ConnectionError),
        ("rate", RpcError),
        ("reauth", RpcError),
    ],
)
async def test_rpc_errors(tmp_path, kind, exception):
    rpc = Rpc(FAKE, tmp_path, timeout=0.15)
    try:
        await rpc.start()
        with pytest.raises(exception) as e:
            await rpc.call("account/read", {"test": kind})
        assert "SECRET" not in str(e.value)
        assert not rpc.pending
        if kind == "rate":
            assert e.value.retry_after == 2
    finally:
        await rpc.close()


@pytest.mark.parametrize("outcome", ["success", "cancel", "error"])
async def test_login_outcomes(tmp_path, outcome):
    rpc = Rpc(FAKE, tmp_path)
    try:
        await rpc.start()
        result = await rpc.call(
            "account/login/start", {"type": "chatgptDeviceCode", "outcome": outcome}
        )
        completed = (await rpc.notifications.get())["params"]
        assert completed["loginId"] == result["loginId"]
        assert completed["success"] == (outcome == "success")
        if outcome != "success":
            await rpc.call("account/login/cancel", {"loginId": result["loginId"]})
        account = (await rpc.call("account/read"))["account"]
        assert bool(account) == (outcome == "success")
    finally:
        await rpc.close()


async def test_restart_after_exit(tmp_path):
    rpc = Rpc(FAKE, tmp_path, timeout=0.3)
    try:
        await rpc.start()
        with pytest.raises(ConnectionError):
            await rpc.call("account/read", {"test": "die"})
        await asyncio.sleep(0.05)
        await rpc.start()
        assert await rpc.call("account/read")
    finally:
        await rpc.close()


async def test_live_provider_without_login_uses_no_existing_session(tmp_path):
    # Synthetic process deliberately returns no rate-limit schema: must reject it.
    from app.providers.codex import CodexProvider
    import jsonschema

    (tmp_path / "fake-invalid-schema").touch()
    p = CodexProvider(Rpc(FAKE, tmp_path))
    try:
        with pytest.raises(jsonschema.ValidationError):
            await p.fetch()
    finally:
        await p.close()
