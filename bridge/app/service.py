import asyncio
import contextlib
import random
import time
from pathlib import Path
from app.models import Snapshot, Account
from app.providers.codex import AuthRequired
from app.providers.rpc import RpcError


class Cache:
    def __init__(self, provider, label="Arbeit", clock=time.time):
        self.provider, self.clock = provider, clock
        self.snapshot = Snapshot(source=provider.source, account=Account(label=label))
        self.event = asyncio.Event()
        self.lock = asyncio.Lock()
        self.last_refresh = -100.0
        self.expiry_refreshed = set()
        self.task = None
        self.notification_task = None

    def clear_account(self, state="loading"):
        self.snapshot = Snapshot(
            source=self.provider.source,
            account=Account(
                id=self.snapshot.account.id, label=self.snapshot.account.label
            ),
            connection={"state": state},
        )
        self.expiry_refreshed.clear()

    def read(self):
        if (
            getattr(self.provider, "auth_changed", lambda: False)()
            or (
                getattr(
                    getattr(self.provider, "rpc", None), "home", Path("/nonexistent")
                )
                / "deskjockey-auth-busy"
            ).exists()
        ):
            self.clear_account()
            self.event.set()
        s = self.snapshot.model_copy(deep=True)
        if (
            s.connection.state == "ok"
            and s.connection.fetched_at is not None
            and self.clock() - s.connection.fetched_at > 300
        ):
            s.connection.state = "stale"
        return s

    def request_refresh(self):
        now = time.monotonic()
        if now - self.last_refresh < 10:
            return False
        self.last_refresh = now
        self.event.set()
        return True

    async def once(self):
        async with self.lock:
            try:
                self.snapshot = await self.provider.fetch()
            except AuthRequired:
                self.clear_account("auth_required")
            except Exception:
                self.snapshot.connection.state = (
                    "offline" if self.snapshot.codex else "error"
                )
                raise

    async def notifications(self):
        rpc = getattr(self.provider, "rpc", None)
        if not rpc:
            return
        while True:
            m = await rpc.notifications.get()
            if m.get("method") in ("account/updated", "account/login/completed"):
                # Drop old profile data before re-reading account state.
                self.clear_account()
                self.event.set()
            elif m.get("method") == "account/rateLimits/updated":
                self.event.set()

    def check_expiry(self):
        s = self.read()
        if not s.codex:
            return
        stamps = [s.codex.banked_resets.next_known_expiry_at]
        stamps += [w.reset_at for w in (s.codex.five_hour, s.codex.weekly) if w]
        # Bounded set of only currently visible timestamps, no history.
        self.expiry_refreshed.intersection_update(stamps)
        for stamp in stamps:
            if (
                stamp is not None
                and stamp <= self.clock()
                and stamp not in self.expiry_refreshed
            ):
                self.expiry_refreshed.add(stamp)
                self.event.set()

    async def run(self):
        delay = 120
        while True:
            self.event.clear()
            failed = False
            try:
                await self.once()
                delay = 120
            except Exception as e:
                failed = True
                retry = e.retry_after if isinstance(e, RpcError) else None
                delay = max(float(retry or 0), min(delay * 2, 900)) + random.uniform(
                    0, 5
                )
            end = time.monotonic() + delay
            while time.monotonic() < end:
                self.check_expiry()
                # Never bypass provider backoff through notifications/refresh-spam.
                if self.event.is_set() and not failed:
                    await asyncio.sleep(2)
                    break
                if failed:
                    await asyncio.sleep(min(1, max(0.01, end - time.monotonic())))
                else:
                    try:
                        await asyncio.wait_for(
                            self.event.wait(), min(1, max(0.01, end - time.monotonic()))
                        )
                    except TimeoutError:
                        pass

    async def start(self):
        self.task = asyncio.create_task(self.run())
        self.notification_task = asyncio.create_task(self.notifications())

    async def close(self):
        for t in (self.task, self.notification_task):
            if t:
                t.cancel()
                with contextlib.suppress(asyncio.CancelledError):
                    await t
        await self.provider.close()
