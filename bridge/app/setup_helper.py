"""Short-lived, loopback-only browser sign-in and HTTPS credential handoff.

Uses a NEW isolated Codex profile. Never reads the user's existing auth cache.
Browser receives an authorization URL and status only, never OAuth tokens.
"""
import argparse
import asyncio
import contextlib
import http.cookies
import json
import re
import secrets
import subprocess
import tempfile
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from datetime import datetime, timezone
from urllib.parse import urlsplit

from app.providers.rpc import Rpc


class SetupError(Exception):
    pass


class DeviceTransportError(SetupError):
    pass


def authorization_url(value):
    p = urlsplit(value)
    if (p.scheme != "https" or p.netloc != "auth.openai.com"
            or p.path != "/oauth/authorize" or p.fragment):
        raise SetupError("Unerwartete Anmeldeseite; Vorgang abgebrochen.")
    return value


def fresh_tokens(home):
    path = Path(home) / "auth.json"
    if path.is_symlink() or path.stat().st_size > 65536:
        raise SetupError("Unerwartete Anmeldedaten.")
    path.chmod(0o600)
    data = json.loads(path.read_text())
    tokens = data.get("tokens") or {}
    result = {}
    for key in ("access_token", "refresh_token", "id_token"):
        value = tokens.get(key)
        if not isinstance(value, str) or not 1 <= len(value) <= 12000:
            raise SetupError("Die Browser-Anmeldung lieferte keine vollständigen Zugangsdaten.")
        result[key] = value
    return result


class Device:
    def __init__(self, base, ca):
        p = urlsplit(base)
        if p.scheme != "https" or not p.hostname or p.username or p.password or p.query or p.fragment or p.path not in ("", "/"):
            raise SetupError("Geräteadresse muss eine HTTPS-Basisadresse sein.")
        if p.port not in (None, 443):
            raise SetupError("DeskJockey verwendet HTTPS auf Port 443.")
        self.base, self.ca = "https://" + p.hostname, str(Path(ca).resolve())
        if not Path(self.ca).is_file():
            raise SetupError("Vertrauenswürdiges Gerätezertifikat fehlt.")
        self.cookie = self.csrf = ""
        self.proc = None
        self.lock = threading.Lock()

    def request(self, path, body=None):
        # Secret headers and token bodies go through stdin, not argv/files.
        config = {"url": self.base + path, "cacert": self.ca}
        lines = [f"{k} = {json.dumps(v)}" for k, v in config.items()]
        headers = ["Content-Type: application/json", "Expect:", "Origin: " + self.base]
        if self.cookie:
            headers += ["Cookie: " + self.cookie, "X-DeskJockey-CSRF: " + self.csrf]
        lines += ["header = " + json.dumps(h) for h in headers]
        if body is not None:
            payload = json.dumps(body, separators=(",", ":"))
            if len(payload.encode()) > 32768:
                raise SetupError("Anmeldedaten überschreiten die Gerätegrenze.")
            lines += ["data = " + json.dumps(payload)]
        cmd = ["/usr/bin/curl", "--silent", "--show-error", "--noproxy", "*",
               "--ipv4", "--curves", "prime256v1", "--http1.1", "--max-time", "40",
               "--max-filesize", "32768", "--dump-header", "-", "--config", "-"]
        with self.lock:
            self.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                         stderr=subprocess.PIPE)
            proc = self.proc
        try:
            output, _ = proc.communicate(("\n".join(lines) + "\n").encode(), timeout=45)
            if proc.returncode or len(output) > 49152:
                raise DeviceTransportError("HTTPS-Verbindung zum Gerät unterbrochen. Zertifikat und Erreichbarkeit prüfen.")
            head, sep, raw = output.partition(b"\r\n\r\n")
            if not sep:
                raise DeviceTransportError("Unvollständige Geräteantwort.")
            status = int(head.splitlines()[0].split()[1])
            for h in head.decode("latin1").splitlines():
                if h.lower().startswith("set-cookie:"):
                    cookie = h.split(":", 1)[1].strip().split(";", 1)[0]
                    if re.fullmatch(r"DJSession=[0-9a-f]{48}", cookie):
                        self.cookie = cookie
            data = json.loads(raw)
            if status not in (200, 202):
                if status == 403:
                    raise SetupError("Gerätefreigabe fehlt oder ist abgelaufen. Web-Setup öffnen und aktuelle PIN verwenden.")
                raise SetupError(f"Gerät hat die Anfrage abgelehnt (HTTP {status}).")
            return data
        except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
            if proc.poll() is None:
                proc.kill()
                proc.communicate()
            raise DeviceTransportError("Geräteverbindung nicht abgeschlossen.") from exc
        finally:
            with self.lock:
                if self.proc is proc:
                    self.proc = None

    def pair(self, pin):
        self.request("/api/pair", {"pin": pin})
        state = self.request("/api/state")
        csrf = state.get("csrf", "")
        if not re.fullmatch(r"[0-9a-f]{32}", csrf):
            raise SetupError("Ungültige Gerätefreigabe.")
        self.csrf = csrf
        if not state.get("wifi") or not state.get("clock"):
            raise SetupError("DeskJockey benötigt verbundenes WLAN und synchronisierte Uhr.")

    def close(self):
        with self.lock:
            if self.proc and self.proc.poll() is None:
                self.proc.terminate()
            self.cookie = self.csrf = ""


class Helper:
    def __init__(self, device, binary, rpc_factory=Rpc, report=None):
        self.device, self.binary, self.rpc_factory = device, binary, rpc_factory
        self.lock = threading.Lock()
        self.status = {"phase": "ready", "message": "Display-PIN eingeben, danach Browser-Anmeldung öffnen.", "auth_url": ""}
        self.thread = None
        self.loop = self.task = None
        self.finished_at = None
        self.report = Path(report) if report else None

    def record(self, values):
        if self.report:
            with contextlib.suppress(OSError):
                self.report.parent.mkdir(parents=True, exist_ok=True)
                temp = self.report.with_suffix(".tmp")
                temp.write_text(json.dumps({"checked_at_utc": datetime.now(timezone.utc).isoformat(), **values}, indent=2) + "\n")
                temp.chmod(0o600)
                temp.replace(self.report)

    def update(self, phase, message, auth_url=""):
        with self.lock:
            self.status = {"phase": phase, "message": message, "auth_url": auth_url}

    def read(self):
        with self.lock:
            return dict(self.status)

    def start(self, pin):
        if not re.fullmatch(r"[0-9]{6}", pin):
            raise SetupError("Sechsstellige Display-PIN erforderlich.")
        with self.lock:
            if self.finished_at is not None or (self.thread and self.thread.is_alive()):
                raise SetupError("Eine Einrichtung läuft bereits.")
            self.status = {"phase": "pairing", "message": "Gerät wird freigegeben …", "auth_url": ""}
            self.thread = threading.Thread(target=lambda: asyncio.run(self.run(pin)), daemon=False)
            self.thread.start()

    async def run(self, pin):
        self.loop, self.task = asyncio.get_running_loop(), asyncio.current_task()
        rpc, login_id, completed = None, None, False
        try:
            # TemporaryDirectory creates a private 0700 directory. File store is
            # forced by Rpc; existing ~/.codex and OS keychain are not imported.
            with tempfile.TemporaryDirectory(prefix="deskjockey-login-") as home:
                try:
                    await asyncio.to_thread(self.device.pair, pin)
                    pin = ""
                    # Stop an older on-device device-code poll before handing
                    # over new credentials. This preserves the admin session.
                    await asyncio.to_thread(self.device.request, "/api/logout", {})
                    until = time.monotonic() + 60
                    while time.monotonic() < until:
                        old = await asyncio.to_thread(self.device.request, "/api/state")
                        if old.get("login") == "signed_out":
                            break
                        await asyncio.sleep(.5)
                    else:
                        raise SetupError("Gerät ist noch mit einer älteren Anmeldung beschäftigt.")
                    rpc = self.rpc_factory(self.binary, home, timeout=30)
                    await rpc.start()
                    response = await rpc.call("account/login/start", {"type": "chatgpt"})
                    login_id = response["loginId"]
                    link = authorization_url(response["authUrl"])
                    self.update("browser", "Offizielle OpenAI-Anmeldung öffnen und bestätigen.", link)
                    async with asyncio.timeout(900):
                        while True:
                            event = await rpc.notifications.get()
                            p = event.get("params", {})
                            if event.get("method") == "account/login/completed" and p.get("loginId") == login_id:
                                if not p.get("success"):
                                    raise SetupError("OpenAI-Anmeldung abgebrochen oder fehlgeschlagen.")
                                completed = True
                                break
                    self.update("handoff", "Anmeldung bestätigt. Sichere Übergabe an DeskJockey …")
                    tokens = fresh_tokens(home)
                    transfer = secrets.token_hex(16)
                    try:
                        try:
                            await asyncio.to_thread(self.device.request, "/api/helper-login",
                                                    {"transfer_id": transfer, "tokens": tokens})
                        except DeviceTransportError:
                            # The device may have accepted the handoff before
                            # its reply was lost. Confirm receipt, never replay.
                            pass
                    finally:
                        tokens.clear()
                    deadline = time.monotonic() + 90
                    while time.monotonic() < deadline:
                        try:
                            state = await asyncio.to_thread(self.device.request, "/api/state")
                        except DeviceTransportError:
                            await asyncio.sleep(1)
                            continue
                        if state.get("helper_transfer") == transfer and state.get("mode") == "direct" and state.get("diagnostics", {}).get("authenticated"):
                            break
                        await asyncio.sleep(1)
                    else:
                        raise SetupError("Übergabe vom Gerät nicht bestätigt. Lokalen Gerätestatus prüfen.")
                finally:
                    if rpc:
                        if login_id and not completed:
                            with contextlib.suppress(Exception):
                                await rpc.call("account/login/cancel", {"loginId": login_id})
                        # Do not log out/revoke: the device owns these tokens now.
                        await rpc.close()
            self.update("complete", "Anmeldung an DeskJockey übergeben. Das Gerät lädt die Kontowerte eigenständig; der Helfer wird beendet.")
            self.record({"phase": "complete", "handoff_confirmed": True, "direct_mode": True,
                         "profile_removed": not Path(home).exists(), "app_server_stopped": getattr(rpc, "proc", None) is None})
            self.finished_at = time.monotonic()
        except asyncio.CancelledError:
            self.update("error", "Einrichtung abgebrochen; temporäres Anmeldeprofil entfernt.")
        except Exception as exc:
            self.update("error", str(exc) if isinstance(exc, SetupError) else "Einrichtung nicht abgeschlossen. Geräteverbindung und Codex-Version prüfen.")
        finally:
            pin = ""
            self.device.close()
            self.task = self.loop = None

    def cancel(self):
        self.device.close()
        if self.loop and self.task:
            with contextlib.suppress(RuntimeError):
                self.loop.call_soon_threadsafe(self.task.cancel)


PAGE = '''<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DeskJockey · Browser-Anmeldung</title>
<style>:root{color-scheme:dark;font:17px system-ui;background:#111923;color:#edf2f7}body{max-width:660px;margin:50px auto;padding:24px}section{padding:24px;background:#1c2834;border:1px solid #456;border-radius:12px}h1{font-size:32px}button,input,a.button{font:inherit;padding:12px;border-radius:6px;border:1px solid #789}input{display:block;margin:10px 0;width:180px}button,a.button{background:#a9d6cb;color:#102222;cursor:pointer}a.button{display:inline-block;text-decoration:none}a{color:#a9d6cb}small{color:#b4c3ce}.hidden{display:none!important}</style>
<small>DJ-28 · Einmalige Einrichtung auf diesem Rechner</small><h1>DeskJockey verbinden</h1><section><p id="status" role="status">Display-PIN eingeben.</p><form id="pair"><label for="pin">Aktuelle PIN · Status → Web-Setup</label><input id="pin" inputmode="numeric" autocomplete="one-time-code" maxlength="6" required><button id="start">Browser-Anmeldung vorbereiten</button></form><p><a id="open" class="button hidden" target="_blank" rel="noopener noreferrer">Mit ChatGPT anmelden ↗</a></p><p id="finish" class="hidden"><a href="https://deskjockey.local" target="_blank" rel="noopener noreferrer">DeskJockey öffnen ↗</a></p></section><p><small>Passwort und MFA ausschließlich bei OpenAI eingeben. Dieser Helfer verwendet ein neues, getrenntes Anmeldeprofil und beendet sich nach der Übergabe. Danach benötigt DeskJockey keine laufende Bridge. Nach einem Geräte-Neustart bitte erneut anmelden.</small></p>
<script>const csrf=CSRF_VALUE;let stopped=false;const $=id=>document.getElementById(id);async function state(){if(stopped)return;try{const r=await fetch('/state',{cache:'no-store'});if(!r.ok)throw Error();const d=await r.json();$('status').textContent=d.message;$('pair').classList.toggle('hidden',!['ready','error'].includes(d.phase));$('start').disabled=!['ready','error'].includes(d.phase);const link=$('open');link.classList.toggle('hidden',d.phase!=='browser');if(d.auth_url)link.href=d.auth_url;if(d.phase==='complete'){stopped=true;$('finish').classList.remove('hidden');}}catch(e){$('status').textContent='Helfer beendet oder nicht erreichbar. Bei Bedarf neu starten.';}if(!stopped)setTimeout(state,1500);} $('pair').onsubmit=async e=>{e.preventDefault();$('start').disabled=true;try{const r=await fetch('/start',{method:'POST',headers:{'Content-Type':'application/json','X-DeskJockey-Helper-CSRF':csrf},body:JSON.stringify({pin:$('pin').value})});$('pin').value='';const d=await r.json();if(!r.ok)throw Error(d.error);await state();}catch(e){$('status').textContent=e.message;$('start').disabled=false;}};state();</script></html>'''


def make_server(helper, port):
    nonce = secrets.token_hex(32)
    expected_host = f"127.0.0.1:{port}"

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass  # no URLs, PINs, state parameters or credentials in access logs

        def reply(self, code, body, html=False, cookie=False):
            data = body.encode() if html else json.dumps(body).encode()
            self.send_response(code)
            for key, value in {"Content-Type": "text/html; charset=utf-8" if html else "application/json",
                               "Content-Length": str(len(data)), "Cache-Control": "no-store",
                               "Referrer-Policy": "no-referrer", "X-Content-Type-Options": "nosniff",
                               "Content-Security-Policy": "default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'"}.items():
                self.send_header(key, value)
            if cookie:
                # HTTP is exclusively loopback; HttpOnly and SameSite enforce
                # browser isolation. Tokens never travel through this server.
                self.send_header("Set-Cookie", f"DJHelper={nonce}; HttpOnly; SameSite=Strict; Path=/")
            self.end_headers()
            with contextlib.suppress(BrokenPipeError, ConnectionResetError):
                self.wfile.write(data)

        def allowed(self, mutation=False):
            if self.headers.get("Host") != expected_host:
                return False
            cookies = http.cookies.SimpleCookie()
            with contextlib.suppress(http.cookies.CookieError):
                cookies.load(self.headers.get("Cookie", ""))
            value = cookies.get("DJHelper")
            if not value or not secrets.compare_digest(value.value, nonce):
                return False
            return not mutation or (self.headers.get("Origin") == "http://" + expected_host and
                                    secrets.compare_digest(self.headers.get("X-DeskJockey-Helper-CSRF", ""), nonce))

        def do_GET(self):
            if self.headers.get("Host") != expected_host:
                return self.reply(403, {"error": "Host nicht erlaubt"})
            if self.path == "/":
                return self.reply(200, PAGE.replace("CSRF_VALUE", json.dumps(nonce)), html=True, cookie=True)
            if self.path == "/state" and self.allowed():
                return self.reply(200, helper.read())
            self.reply(403, {"error": "Lokale Sitzung erforderlich"})

        def do_POST(self):
            if not self.allowed(True) or self.path != "/start":
                return self.reply(403, {"error": "Lokale Sitzung oder Ursprung ungültig"})
            try:
                length = int(self.headers.get("Content-Length", 0))
                if not 1 <= length <= 128:
                    raise SetupError("Ungültige Anfrage.")
                data = json.loads(self.rfile.read(length))
                helper.start(data.get("pin", ""))
                self.reply(202, {"started": True})
            except Exception as exc:
                self.reply(400, {"error": str(exc) if isinstance(exc, SetupError) else "Ungültige Anfrage."})

    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    expected_host = f"127.0.0.1:{server.server_port}"
    server.daemon_threads = True
    return server


def main():
    root = Path(__file__).resolve().parents[2]
    p = argparse.ArgumentParser(prog="deskjockey-setup")
    p.add_argument("--device", default="https://deskjockey.local")
    p.add_argument("--ca", default=str(root / "secrets/deskjockey-device-cert.pem"))
    p.add_argument("--codex", default=str(root / "tools/node_modules/.bin/codex"))
    p.add_argument("--port", type=int, default=8765)
    p.add_argument("--no-browser", action="store_true")
    args = p.parse_args()
    helper = Helper(Device(args.device, args.ca), args.codex,
                    report=root / ".build/setup-helper-result.json")
    server = make_server(helper, args.port)
    server.timeout = .5
    url = f"http://127.0.0.1:{server.server_port}/"
    print("DeskJockey Einrichtungshelfer: " + url, flush=True)
    if not args.no_browser:
        webbrowser.open(url)
    deadline = time.monotonic() + 900
    try:
        while time.monotonic() < deadline:
            server.handle_request()
            if helper.finished_at and time.monotonic() - helper.finished_at > 6:
                break
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        helper.cancel()
        if helper.thread:
            helper.thread.join(timeout=50)
        print("DeskJockey Einrichtungshelfer beendet.", flush=True)


if __name__ == "__main__":
    main()
