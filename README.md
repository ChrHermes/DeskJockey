# DeskJockey · DJ-28

**[Einrichten per QR-Code](docs/STANDALONE-SETUP.md)** mit der Standalone-Firmware. Bei gespeichertem WLAN am Display „QR-Code anzeigen“ antippen und die Anmeldung im Browser bei OpenAI bestätigen. Der ESP32 lädt die Limits im Direktmodus alle 30 Sekunden über WLAN. Auch zur Einrichtung ist keine PC-Software nötig. Die Anmeldung wird verschlüsselt gespeichert. Über die Titelleiste erreichst du **WLAN wechseln**, Kontowechsel und Abmeldung. Der DJ-28 merkt sich zwei WLANs und behält die Anmeldung beim [Netzwechsel](docs/STANDALONE-SETUP.md#wlan-wechseln-auch-unterwegs). Ohne erreichbares Netz erscheint der Setup-QR-Code automatisch.

DeskJockey ist ein eigenständiges Schreibtisch-Gadget mit 2,8-Zoll-Touchscreen, vier Seiten, fünf Designs und lokalem Fokus-Timer. Codex-Kontoreserven sind die erste Integration. Kein Chatclient, keine Guthaben-Einlösung. Standardhostname: **deskjockey.local**.

Komponenten: **deskjockey-firmware** (`firmware/`), **deskjockey-bridge** (`bridge/`), perspektivisch **deskjockey-agent**. Repositoryname: `deskjockey`; der vorgegebene lokale Ordner heißt `DeskJockey`.

Verbindliche Grundlage: [Auftrag](Codex-Desk-Display-Taskpaket.md) mit den Namens-/Gestaltungsergänzungen des Nutzers. [Fortlaufender Status und offene Abnahmen](docs/STATUS.md), [Hardwaretest](docs/HARDWARE.md), [Setup/Betrieb](docs/SETUP.md), [Sicherheit](docs/SECURITY.md), [Architektur](docs/ARCHITECTURE.md), [Backlog](docs/BACKLOG.md).

## Standalone und Webeinrichtung

Auf ausdrücklichen Nutzerwunsch gibt es zusätzlich einen **experimentellen Direktmodus ohne laufende Bridge** mit lokaler HTTPS-Weboberfläche unter **https://deskjockey.local**. WLAN-Ersteinrichtung erfolgt über ein temporäres, geschütztes Setup-WLAN und https://192.168.4.1. Anmeldung startet am Display oder auf der Geräte-Webseite und wird bei OpenAI bestätigt; das Gerät erneuert eine gespeicherte Anmeldung nach Stromverlust selbstständig. [Einrichtungsanleitung](docs/STANDALONE-SETUP.md) · [verbindliche Architekturänderung](docs/ARCHITECTURE-UPDATE.md). Dieser Abschnitt ersetzt die frühere Aussage, dass Live-Daten grundsätzlich eine Bridge benötigen.

## Seiten und Designs

Die Übersicht zeigt die Uhr mit Datum, den Fokus-Timer und beide Kontoreserven. Tippe auf einen Bereich, um die zugehörige Seite zu öffnen. Die Titelleiste führt in die Einstellungen. Im Standalone-Profil übernimmt **Fuer alle** das aktuelle Design für alle vier Seiten.

Die Vorschau verwendet Beispieldaten. Von oben nach unten siehst du Mint, Retro, Signal, Papier und Orbit. Die Spalten zeigen Limits, Fokus, Uhr und Übersicht. Auf der Limits-Seite steht bei jedem Zeitfenster, wie lange es bis zum Reset dauert und an welchem Tag und zu welcher Uhrzeit er stattfindet (Berliner Zeit).

![Alle 20 Displayansichten](docs/display-preview.png)

## Sofort ohne Konto testen

Python 3.12, Node 22.14.0, C++17-Compiler und Git vorausgesetzt. Alle Befehle im Repository, auf Windows `.venv\Scripts\` statt `.venv/bin/` verwenden; Testskript ggf. in Git Bash oder die darin genannten Befehle einzeln ausführen.

```sh
python3.12 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.lock
npm ci --prefix tools
# Einmaliges individuelles Geräte-Secret; Ausgabe wird nicht ins Terminal geschrieben:
.venv/bin/python scripts/init_secret.py
export PYTHONPATH="$PWD/bridge"
export DJ_TOKEN_FILE="$PWD/secrets/device-token"
export DJ_PROVIDER=mock
.venv/bin/uvicorn app.main:create_app --factory --host 127.0.0.1 --port 8742 --no-access-log
```

Die Mock-Bridge zeigt stets `source=mock`. Sie erzeugt synthetische 87 % / 41 %, 125.50 Credits und 2 Resets. Ohne Konto nutzbar; niemals automatischer Fallback im Live-Modus. `/healthz` ist öffentlich und inhaltsarm; alle `/api/v1/*`-Routen erfordern Bearer-Auth. Mit anderem Terminal: `PYTHONPATH=bridge .venv/bin/python scripts/check_bridge.py` prüft Health/Auth/Snapshot ohne Secret-Ausgabe.

## Firmware früh testen

Am angeschlossenen DJ-28 wurde inzwischen **ILI9341** elektronisch identifiziert und `dj28-ili9341-mock` erfolgreich geflasht. Die Originalfirmware ist gesichert/verifiziert. [Messwerte und Erkennung](docs/HARDWARE.md). Für denselben strikt offline gestarteten Test: `.venv/bin/pio run -d firmware -e dj28-ili9341-mock -t upload --upload-port /dev/cu.DEIN_PORT`. Dieses Profil nutzt auch bei gespeicherter Netzwerk-Konfiguration nur Mock-Daten und ausgeschaltetes WLAN.

Die Default-Firmware hat lokale Mock-Daten und benötigt keine Bridge/WLAN. **Erst Platinenrevision identifizieren und Originalfirmware sichern.** Siehe [Hardware-Checkliste](docs/HARDWARE.md).

```sh
.venv/bin/pio run -d firmware -e dj28-ili9341 -e dj28-st7789
.venv/bin/pio device list
# E32R28T Original (ILI9341); bei E32R28T-1 stattdessen dj28-st7789:
.venv/bin/pio run -d firmware -e dj28-ili9341 -t upload --upload-port /dev/cu.DEIN_PORT
.venv/bin/pio device monitor -p /dev/cu.DEIN_PORT -b 115200
```

Beim ersten Start fünf Ziele antippen. USB `d`: Display-/Rohwerttest; `c`: Kalibrierung; `h`: freier Heap. Horizontal wischen wechselt zwischen Limits, Fokus, Uhr und Übersicht. Vertikal wischen wechselt das Design der jeweiligen Seite. Credits/Resets öffnen Details, Reset-Liste vertikal blättern; Die Titelleiste öffnet die Einstellungen. Fokus: 25/50 wählen, Start/Pause/Fortsetzen und Beenden. Nach Stromverlust startet Fokus bewusst in Idle.

Für WLAN/Bridge `firmware/include/config.example.h` nach `config.local.h` kopieren, lokal ausfüllen und erneut bauen. Secrets bleiben ignoriert; Konfiguration wird in NVS übernommen. Live ausschließlich HTTPS mit CA. Nur für lokale Mock-Daten dürfen explizit `http://...` und `DJ_MOCK_HTTP=1` gesetzt werden. Im optionalen Bridge-Modus ruft das Gerät den Cache alle 30 Sekunden ab. Der Bridge-Provider aktualisiert diesen standardmäßig etwa alle 120 Sekunden. [Details und Zertifikate](docs/SETUP.md).

## Echter Account – ausdrücklich durch den Nutzer

Keine vorhandene Codex-Anmeldung verwenden. Eigenes Auth-Verzeichnis und feste CLI-Version:

```sh
export PYTHONPATH="$PWD/bridge"
export DJ_CODEX_BIN="$PWD/tools/node_modules/.bin/codex"
export DJ_CODEX_HOME="$HOME/.deskjockey-auth/work"
export DJ_ACCOUNT_LABEL=Arbeit
.venv/bin/python -m app.admin status
.venv/bin/python -m app.admin login
# Offiziellen Gerätecode im eigenen Browser bestätigen; keine Passwörter hier eingeben.
.venv/bin/python -m app.admin snapshot
export DJ_PROVIDER=live
export DJ_TOKEN_FILE="$PWD/secrets/device-token"
# Loopback-Upstream: für das Gerät HTTPS-Reverse-Proxy vorschalten.
.venv/bin/uvicorn app.main:create_app --factory --host 127.0.0.1 --port 8742 --no-access-log
```

Cache prüfen (ohne Providerabruf): `.venv/bin/python -m app.admin cache` mit DJ_TOKEN_FILE und optional DJ_LOCAL_URL (Default Loopback:8742).

Abmelden: `.venv/bin/python -m app.admin logout` (mit denselben Variablen). Code-Login kann durch Administrator/Kontoeinstellung gesperrt sein. Fallback auf demselben Host und CODEX_HOME: `"$DJ_CODEX_BIN" -c 'cli_auth_credentials_store="file"' login`. Bridge dafür stoppen, anschließend neu starten; im Container Callback und Browser-Erreichbarkeit nach offizieller CLI-Anleitung prüfen. Kein API-Key-Ersatz für ChatGPT-Limits. Echte Login-/Quoten-Abnahme ist offen; es wurden keine Arbeits-/Privatsessions übernommen.

## Tests und Schema

```sh
scripts/test.sh
.venv/bin/pio run -d firmware -e dj28-ili9341 -e dj28-st7789
.venv/bin/python scripts/export_contract.py
# Nur zur bewussten Aktualisierung, danach Diff/Tests prüfen:
tools/node_modules/.bin/codex --version
tools/node_modules/.bin/codex app-server generate-json-schema --out contracts/upstream
```

Fixtures unter `contracts/fixtures` werden von Python **und demselben C++-Parser wie auf dem Gerät** geprüft. Hosttests decken Gesten/Aussetzer/Overlay-Routing, Fokus und millis-Überlauf, Berlin-Sommerzeit und Ablaufwarnungen ab. Python prüft Mapper, API, Cache, RPC-Prozess/Timeouts/Notifications und synthetische Login-Ergebnisse. Hardwaretests und echte Anmeldung sind eigene, nicht durch Build-Erfolg ersetzte Abnahmen.

Nach `scripts/test.sh` erzeugt `.build/test-panel --preview > .build/display.ppm` die Vorschau aus dem UI-Code und den TFT-Schriften. Auf macOS lässt sie sich mit `sips -s format png .build/display.ppm --out docs/display-preview.png` als PNG exportieren.

## Arduino IDE 2 – identischer Quellcode

```sh
.venv/bin/python scripts/export_arduino.py --profile ili9341
# oder --profile st7789
```

`firmware/arduino-export/DeskJockey/DeskJockey.ino` öffnen. Boardpaket **esp32 by Espressif Systems 2.0.17**, Board **ESP32 Dev Module**, Flash **4MB**, Partition **Default 4MB with spiffs**, Rotation 1. TFT_eSPI **2.5.43**, ArduinoJson **7.3.1**, XPT2046_Touchscreen **1.4.0**, konkret Commit **f956c5d8ce3bf39169c7378416b89e7cfe70a034** installieren (ZIP dieses Commits oder lokale PlatformIO-Bibliothek verwenden). `build_opt.h` injiziert die vollständige lokale Displaykonfiguration auch beim Bibliotheksbuild. Keine globale User_Setup.h editieren. Der Export enthält Kopien des Quellstands; Änderungen immer unter `firmware/src`/`include` durchführen und erneut exportieren. Upload erst nach Hardwareprüfung.

Mit Arduino CLI und denselben Bibliotheken:

```sh
arduino-cli core install esp32:esp32@2.0.17 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn esp32:esp32:esp32 --libraries firmware/.pio/libdeps/dj28-ili9341 firmware/arduino-export/DeskJockey
arduino-cli upload --fqbn esp32:esp32:esp32 -p /dev/cu.DEIN_PORT firmware/arduino-export/DeskJockey
```

## Docker / Synology

```sh
cp .env.example .env
.venv/bin/python scripts/init_secret.py
# Falls Dateisecret für Container-UID 10001 nicht lesbar: siehe SECURITY.md.
docker compose build
docker compose up -d
# Lokaler interaktiver Login bei explizit gewünschtem Live-Modus:
docker compose exec deskjockey-bridge deskjockey-admin login
# DJ_PROVIDER=live in .env setzen, TLS/Netzerreichbarkeit konfigurieren:
docker compose up -d
# Logout:
docker compose exec deskjockey-bridge deskjockey-admin logout
```

Nur Loopback-Portfreigabe als Default. Auth-Volume bleibt getrennt vom Image erhalten. Ausführliche [Synology-/TLS-Anleitung](docs/SETUP.md). Keine Portfreigabe ins Internet, keine Annahme eines vorhandenen Büro-VPN.
