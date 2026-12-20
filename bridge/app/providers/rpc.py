import asyncio
import contextlib
import json
import os
from pathlib import Path

ALLOWED = {
    "initialize",
    "account/read",
    "account/rateLimits/read",
    "account/login/start",
    "account/login/cancel",
    "account/logout",
}


class RpcError(Exception):
    def __init__(self, code, retry_after=None):
        super().__init__(f"App-Server Fehler ({code})")
        self.code, self.retry_after = code, retry_after


class Rpc:
    def __init__(self, binary, home, timeout=15):
        self.binary, self.home, self.timeout = (
            binary,
            Path(home).expanduser().resolve(),
            timeout,
        )
        self.proc = None
        self.pending = {}
        self.serial = 0
        self.notifications = asyncio.Queue(maxsize=64)
        self.tasks = []
        self.start_lock = asyncio.Lock()

    async def start(self):
        async with self.start_lock:
            if self.proc and self.proc.returncode is None:
                return
            await self.close()
            if self.home == (Path.home() / ".codex").resolve():
                raise ValueError("Dediziertes CODEX_HOME erforderlich")
            self.home.mkdir(mode=0o700, parents=True, exist_ok=True)
            self.home.chmod(0o700)
            # Never inherit the developer's API keys or auth settings.
            env = {
                k: v
                for k, v in os.environ.items()
                if not (k.startswith(("OPENAI_", "CODEX_")) or k.endswith("API_KEY"))
            }
            env["CODEX_HOME"] = str(self.home)
            version = await asyncio.create_subprocess_exec(
                self.binary, "--version", stdout=asyncio.subprocess.PIPE, env=env
            )
            out, _ = await version.communicate()
            if out.strip() != b"codex-cli 0.179.0":
                raise RuntimeError("Codex 0.179.0 erforderlich; Schema neu pruefen")
            self.proc = await asyncio.create_subprocess_exec(
                self.binary,
                "-c",
                'cli_auth_credentials_store="file"',
                "app-server",
                stdin=asyncio.subprocess.PIPE,
                stdout=asyncio.subprocess.PIPE,
                stderr=asyncio.subprocess.PIPE,
                env=env,
                limit=1024 * 1024,
            )
            self.tasks = [
                asyncio.create_task(self._read()),
                asyncio.create_task(self._drain()),
            ]
            await self.call(
                "initialize",
                {
                    "clientInfo": {
                        "name": "deskjockey-bridge",
                        "title": "DeskJockey",
                        "version": "0.1.0",
                    },
                    "capabilities": {"experimentalApi": False},
                },
            )
            self._write({"method": "initialized"})

    def _write(self, message):
        if not self.proc or self.proc.returncode is not None:
            raise ConnectionError("App-Server beendet")
        self.proc.stdin.write((json.dumps(message) + "\n").encode())

    async def call(self, method, params=None):
        if method not in ALLOWED:
            raise ValueError("Methode nicht freigegeben")
        self.serial += 1
        ident = self.serial
        future = asyncio.get_running_loop().create_future()
        self.pending[ident] = future
        try:
            self._write({"id": ident, "method": method, "params": params or {}})
            await self.proc.stdin.drain()
            return await asyncio.wait_for(future, self.timeout)
        finally:
            self.pending.pop(ident, None)

    async def _read(self):
        try:
            while line := await self.proc.stdout.readline():
                m = json.loads(line)
                if not isinstance(m, dict):
                    raise ValueError("Malformed JSON-RPC")
                if "id" in m and "method" not in m:
                    f = self.pending.get(m["id"])
                    if f and not f.done():
                        if "error" in m:
                            e = m["error"]
                            f.set_exception(
                                RpcError(
                                    e.get("code"),
                                    (e.get("data") or {}).get("retryAfterSeconds"),
                                )
                            )
                        elif "result" in m:
                            f.set_result(m["result"])
                        else:
                            raise ValueError("Malformed JSON-RPC response")
                elif "method" in m:
                    if "id" in m:  # no tools/approvals supported
                        self._write(
                            {
                                "id": m["id"],
                                "error": {"code": -32601, "message": "Unsupported"},
                            }
                        )
                    else:
                        if self.notifications.full():
                            self.notifications.get_nowait()
                        self.notifications.put_nowait(m)
        except (ValueError, OSError):
            pass
        finally:
            for f in list(self.pending.values()):
                if not f.done():
                    f.set_exception(ConnectionError("App-Server Stream beendet"))
            if self.proc and self.proc.returncode is None:
                self.proc.terminate()

    async def _drain(self):
        # Drain stderr separately, deliberately never log raw provider/auth data.
        while await self.proc.stderr.read(4096):
            pass

    async def close(self):
        for task in self.tasks:
            task.cancel()
        for task in self.tasks:
            with contextlib.suppress(asyncio.CancelledError):
                await task
        self.tasks = []
        if self.proc and self.proc.returncode is None:
            self.proc.terminate()
            try:
                await asyncio.wait_for(self.proc.wait(), 3)
            except TimeoutError:
                self.proc.kill()
                await self.proc.wait()
        self.proc = None
