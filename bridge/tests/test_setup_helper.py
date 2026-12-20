import asyncio
import json
import re
import threading
from pathlib import Path

import httpx
import pytest

from app.setup_helper import Device, DeviceTransportError, Helper, SetupError, authorization_url, make_server


class FakeDevice:
    def __init__(self):
        self.transfer = None
        self.closed = False

    def pair(self, pin):
        assert pin == "123456"

    def request(self, path, body=None):
        if path == "/api/helper-login":
            self.transfer = json.loads(json.dumps(body))
            return {"queued": True}
        if path == "/api/state":
            if not self.transfer:
                return {"login": "signed_out"}
            return {"mode": "direct", "helper_transfer": self.transfer["transfer_id"],
                    "diagnostics": {"authenticated": True}}
        assert path == "/api/logout"
        return {"ok": True}

    def close(self):
        self.closed = True


class FakeRpc:
    instances = []

    def __init__(self, binary, home, timeout):
        self.home = Path(home)
        self.notifications = asyncio.Queue()
        self.closed = False
        self.calls = []
        self.instances.append(self)

    async def start(self):
        assert self.home.stat().st_mode & 0o777 == 0o700

    async def call(self, method, params):
        self.calls.append(method)
        assert method != "account/logout"  # never revoke the device's credentials
        if method == "account/login/start":
            assert params == {"type": "chatgpt"}
            tokens = {k: "TEST_ONLY_" + k for k in ("id_token", "access_token", "refresh_token")}
            (self.home / "auth.json").write_text(json.dumps({"tokens": tokens}))
            self.notifications.put_nowait({"method": "account/login/completed",
                                          "params": {"loginId": "test", "success": True}})
            return {"loginId": "test", "authUrl": "https://auth.openai.com/oauth/authorize?state=test"}
        return {}

    async def close(self):
        self.closed = True


async def test_fresh_browser_login_handoff_and_cleanup():
    device = FakeDevice()
    helper = Helper(device, "unused", rpc_factory=FakeRpc)
    await helper.run("123456")
    rpc = FakeRpc.instances[-1]
    assert rpc.closed and not rpc.home.exists()
    assert device.closed
    assert helper.read()["phase"] == "complete"
    assert helper.read()["auth_url"] == ""
    assert set(device.transfer["tokens"]) == {"id_token", "access_token", "refresh_token"}
    assert len(device.transfer["transfer_id"]) == 32
    assert "TEST_ONLY" not in json.dumps(helper.read())


async def test_failure_removes_profile_and_does_not_forward_raw_exception():
    class Broken(FakeRpc):
        async def call(self, method, params):
            raise RuntimeError("SECRET_SERVER_DETAIL")
    helper = Helper(FakeDevice(), "unused", rpc_factory=Broken)
    await helper.run("123456")
    rpc = FakeRpc.instances[-1]
    assert rpc.closed and not rpc.home.exists()
    assert helper.read()["phase"] == "error"
    assert "SECRET" not in json.dumps(helper.read())


async def test_lost_handoff_reply_is_confirmed_without_replaying_tokens():
    class LostReply(FakeDevice):
        sends = 0
        def request(self, path, body=None):
            result = super().request(path, body)
            if path == "/api/helper-login":
                self.sends += 1
                raise DeviceTransportError("test lost reply")
            return result
    device = LostReply()
    helper = Helper(device, "unused", rpc_factory=FakeRpc)
    await helper.run("123456")
    assert device.sends == 1
    assert helper.read()["phase"] == "complete"


@pytest.mark.parametrize("url", ["http://auth.openai.com/oauth/authorize", "https://invalid.example/oauth/authorize",
                                  "https://auth.openai.com@invalid.example/oauth/authorize", "https://auth.openai.com/wrong"])
def test_authorization_destination_is_fixed(url):
    with pytest.raises(SetupError):
        authorization_url(url)


def test_loopback_host_origin_cookie_and_csrf_guards():
    class Job:
        count = 0
        def read(self):
            return {"phase": "ready", "message": "Bereit", "auth_url": ""}
        def start(self, pin):
            assert pin == "123456"
            self.count += 1
    job = Job()
    server = make_server(job, 0)
    t = threading.Thread(target=server.serve_forever, daemon=True)
    t.start()
    try:
        base = f"http://127.0.0.1:{server.server_port}"
        with httpx.Client(base_url=base, trust_env=False) as c:
            assert c.get("/state").status_code == 403
            root = c.get("/")
            csrf = re.search(r'const csrf="([a-f0-9]+)"', root.text)[1]
            assert "HttpOnly" in root.headers["set-cookie"]
            assert c.get("/state").status_code == 200
            assert c.get("/", headers={"Host": "invalid.example"}).status_code == 403
            assert c.post("/start", json={"pin": "123456"}).status_code == 403
            h = {"Origin": "https://invalid.example", "X-DeskJockey-Helper-CSRF": csrf}
            assert c.post("/start", json={"pin": "123456"}, headers=h).status_code == 403
            h["Origin"] = base
            response = c.post("/start", json={"pin": "123456"}, headers=h)
            assert response.status_code == 202 and job.count == 1
            assert "access-control-allow-origin" not in response.headers
    finally:
        server.shutdown()
        server.server_close()
        t.join(2)


def test_device_credentials_use_verified_tls_and_stdin(tmp_path, monkeypatch):
    cert = tmp_path / "cert.pem"
    cert.write_text("test public certificate")
    calls = []
    class Process:
        returncode = 0
        def __init__(self, cmd, **kwargs):
            calls.append({"argv": cmd})
        def communicate(self, payload, timeout):
            calls[-1]["stdin"] = payload.decode()
            return b'HTTP/1.1 202 Accepted\r\nContent-Type: application/json\r\n\r\n{"queued":true}', b''
        def poll(self):
            return 0
    monkeypatch.setattr("app.setup_helper.subprocess.Popen", Process)
    device = Device("https://deskjockey.local", cert)
    device.cookie, device.csrf = "DJSession=" + "a" * 48, "b" * 32
    device.request("/api/helper-login", {"tokens": {"access_token": "SENSITIVE_TEST_ONLY"}})
    assert "SENSITIVE_TEST_ONLY" not in " ".join(calls[0]["argv"])
    assert "SENSITIVE_TEST_ONLY" in calls[0]["stdin"]
    assert "--insecure" not in calls[0]["argv"]
    assert 'cacert = ' in calls[0]["stdin"]
    assert "--noproxy" in calls[0]["argv"]
    with pytest.raises(SetupError):
        device.request("/api/helper-login", {"tokens": {"access_token": "x" * 40000}})


@pytest.mark.parametrize("url", ["http://deskjockey.local", "https://user:pass@deskjockey.local", "https://deskjockey.local/?secret=1"])
def test_device_refuses_insecure_or_embedded_secrets(tmp_path, url):
    with pytest.raises(SetupError):
        Device(url, tmp_path / "unused")
