"""Local terminal-only administration; never exposed as HTTP routes."""

import argparse
import asyncio
import json
import os
import sys
from pathlib import Path
from app.providers.rpc import Rpc


async def execute(args):
    if args.command == "cache":
        import urllib.request
        from urllib.parse import urlparse
        from app.models import Snapshot

        url = os.getenv("DJ_LOCAL_URL", "http://127.0.0.1:8742")
        parsed = urlparse(url)
        if parsed.scheme != "https" and not (
            parsed.scheme == "http"
            and parsed.hostname in ("127.0.0.1", "localhost", "::1")
        ):
            raise RuntimeError("Cache-Abfrage nur ueber HTTPS oder Loopback")
        token = Path(os.environ["DJ_TOKEN_FILE"]).read_text().splitlines()[0]
        req = urllib.request.Request(
            url + "/api/v1/snapshot", headers={"Authorization": "Bearer " + token}
        )
        with urllib.request.urlopen(req, timeout=5) as response:
            body = response.read(8193)
        if len(body) > 8192:
            raise RuntimeError("Payload zu gross")
        print(Snapshot.model_validate_json(body).model_dump_json(indent=2))
        return
    home = (
        Path(os.getenv("DJ_CODEX_HOME", "~/.deskjockey-auth/work"))
        .expanduser()
        .resolve()
    )
    rpc = Rpc(os.getenv("DJ_CODEX_BIN", "codex"), home, timeout=30)
    try:
        await rpc.start()
        if args.command in ("login", "logout"):
            # Invalidate running bridge before any auth operation.
            (home / "deskjockey-auth-revision").touch(mode=0o600)
            (home / "deskjockey-auth-busy").touch(mode=0o600)
        if args.command == "login":
            if not sys.stdout.isatty():
                raise RuntimeError(
                    "Login nur in interaktivem Terminal (Code nicht umleiten)"
                )
            response = await rpc.call(
                "account/login/start", {"type": "chatgptDeviceCode"}
            )
            login_id = response["loginId"]
            print(
                "DeskJockey Anmeldung (max. 15 Minuten):",
                response["verificationUrl"],
                response["userCode"],
                flush=True,
            )
            response.clear()  # no persistence
            try:
                async with asyncio.timeout(900):
                    while True:
                        message = await rpc.notifications.get()
                        if message.get("method") == "account/login/completed":
                            p = message.get("params", {})
                            if p.get("loginId") == login_id:
                                if not p.get("success"):
                                    raise RuntimeError(
                                        "Anmeldung fehlgeschlagen oder abgebrochen"
                                    )
                                account = (
                                    await rpc.call(
                                        "account/read", {"refreshToken": False}
                                    )
                                ).get("account")
                                if not account or account.get("type") != "chatgpt":
                                    raise RuntimeError("Kein ChatGPT-Konto angemeldet")
                                print("DeskJockey: Anmeldung bestaetigt")
                                break
            except (TimeoutError, asyncio.CancelledError):
                await rpc.call("account/login/cancel", {"loginId": login_id})
                raise
            finally:
                print(
                    "\033[2J\033[H", end="", flush=True
                )  # remove code from active terminal view
                (home / "deskjockey-auth-revision").touch(mode=0o600)
        elif args.command == "logout":
            await rpc.call("account/logout")
            print("DeskJockey: abgemeldet, Display-Cache wird verworfen")
        elif args.command == "status":
            a = (await rpc.call("account/read", {"refreshToken": False})).get("account")
            print(
                json.dumps(
                    {
                        "authenticated": bool(a and a.get("type") == "chatgpt"),
                        "plan": (a or {}).get("planType"),
                    },
                    ensure_ascii=False,
                )
            )
        elif args.command == "snapshot":
            from app.providers.codex import CodexProvider

            s = await CodexProvider(
                rpc, os.getenv("DJ_ACCOUNT_LABEL", "Arbeit")
            ).fetch()
            print(s.model_dump_json(indent=2))
    finally:
        if args.command in ("login", "logout") and home.exists():
            (home / "deskjockey-auth-busy").unlink(missing_ok=True)
            (home / "deskjockey-auth-revision").touch(mode=0o600)
        await rpc.close()


def main():
    p = argparse.ArgumentParser(prog="deskjockey-admin")
    p.add_argument(
        "command", choices=["login", "logout", "status", "snapshot", "cache"]
    )
    args = p.parse_args()
    try:
        asyncio.run(execute(args))
    except (Exception, KeyboardInterrupt):
        # Raw errors may include provider details or credentials.
        print(
            "DeskJockey: Vorgang nicht abgeschlossen; Version, Verbindung und Anmeldestatus pruefen.",
            file=sys.stderr,
        )
        raise SystemExit(1)


if __name__ == "__main__":
    main()
