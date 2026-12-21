# DeskJockey – laufender Status

**Aktueller Stand** – Der DJ-28 zeigt [vier Seiten in fünf Designs](display-preview.png). Die QR-Anmeldung über ein persönliches Konto, der eigenständige Limitabruf und das Wiederherstellen der gespeicherten Sitzung nach Hardware-Reset sind auf dem DJ-28 bestätigt. Die Firmware vor dem Designupdate hat nach dem Neustart nach rund 26 und 153 Sekunden gültige Limitwerte gemeldet. [Messprotokoll](restored-device-test.json) · [Einrichtung](STANDALONE-SETUP.md)

Die folgenden Einträge sind chronologisch. Frühere Einschränkungen können inzwischen behoben sein. Rohprotokolle aus den Entwicklungsschritten bleiben lokal. Das Repository enthält die bereinigten QR- und Neustarttests sowie die Zusammenfassung in `verification.json`.

## T00 – Bestandsaufnahme
- Spezifikation vollständig gelesen; Benutzerergänzung ersetzt Produkt-/Komponentennamen.
- Neues Repository `deskjockey`, lokal im vorgegebenen Verzeichnis `DeskJockey`. Kein Commit erstellt.
- Python 3.12.6, Node 22.14.0 vorhanden. Kein ESP32-USB-Seriellport gefunden.
- DJ-28: beide Herstellerprofile vorgesehen; tatsächliche Revision, Flashgröße und Factory-Demo noch offen.
- Keine vorhandenen Codex-Sessions werden verwendet. Dediziertes Auth-Verzeichnis; keine Guthabenaktionen.
- Stack: PlatformIO 6.1.18, espressif32 6.10.0 (Arduino 2.0.17), TFT_eSPI 2.5.43, XPT2046 1.4, ArduinoJson 7.3.1; Bridge siehe pyproject.toml.

## T01 – in Arbeit
Lokale Displayprofile, getrennte SPI-Busse und host-testbare Bedienlogik angelegt. Hardwareabnahme offen.

## T02 – implementiert, Buildprüfung läuft
- Offline-Mock, Clean/Retro, Gesten auf Release, Credits-/Reset-/Statusoverlay.
- Hersteller bestätigt ILI9341V (Original), ST7789P3 (-1); getrennte SPI-Pins.
- Touch-Abhängigkeit auf f956c5d8ce3bf39169c7378416b89e7cfe70a034 fixiert (Registry-Version 1.4 nicht verfügbar).

## T03 – implementiert, Tests folgen
FastAPI-Datenmodelle, versionierter Vertrag, begrenzte Felder, explizite Mock-Quelle, Provider-Schnittstelle. Keine Live-Anmeldung durchgeführt.

### Erster verifizierter Firmware-Build
Beide Profile erfolgreich gebaut (PlatformIO, Arduino 2.0.17). ST7789: 47.260 B RAM, 820.121 B Flash; Build-Artefakte unter `firmware/.pio/build/<Profil>/`. TFT_eSPI warnt erwartungsgemäß vor nicht konfiguriertem eigenem Touch: Touch läuft ausschließlich über XPT2046 auf getrenntem Bus. Früher Testablauf in HARDWARE.md. Kein Upload erfolgt.

## T04 – Adapter implementiert
- Codex 0.179.0 projektlokal gepinnt; vollständiges JSON-Schema generiert und abgelegt.
- stdio-RPC, initialize/initialized, korrelierte IDs/Timeouts, getrenntes stderr-Drain ohne Rohlogs, Restart und Backoff.
- Lokale Admin-CLI für Status/Login/Logout/Snapshot; isoliertes CODEX_HOME, Dateispeicher, keine vorhandenen Sessions.
- Mapper für Fensterdauer, Credits, maßgeblichen Resetcount, verfügbare Details, Kürzung und unbekannte Werte. Reset-IDs/Account-E-Mail werden entfernt.
- Reales App-Server-Smoke mit neuem isoliertem Auth-Verzeichnis: `authenticated=false`; keine Anmeldung ausgelöst.
- Echte Anmeldung und Vergleich mit Usage Settings offen; synthetische Login-/RPC-Tests vorhanden.

## T05 – Netzwerk implementiert
- Unabhängige FreeRTOS-Task, HTTP nur explizit für Mock, Live-HTTPS mit CA/Hostname, individuelle Bearer-Auth, 8-KiB-Limit, Schema-Version prüfen.
- Konfiguration über ignorierten Header, danach NVS; kein offener AP. WiFi-Reconnect, mDNS deskjockey.local, Berlin-TZ/NTP, Backoff und konsistente Übergabe.
- Bridge-Cache, Auth-Invalidierung, Stale/Offline und Refreshbegrenzung implementiert. Hardware-WLAN/TLS/Netzausfall noch nicht abgenommen.

## T06 – Fokus abgeschlossen (Software)
- Monotone 25-/50-Minuten-State-Machine, Pause/Fortsetzen/Beenden und Finished, lautlos.
- Touchsteuerung, Dauerwahl persistent; Boot immer Idle. Timer unabhängig von Seite/Netz/Wanduhr.
- Hosttests einschließlich millis-Rollover, Seiten-/Overlay-Routing und Berlin-DST bestanden. Physische Taste ausschließlich Backlog T08.

## T07 – Integration/Abnahme läuft
- Compose und nicht privilegiertes Containerimage bauen; authentifizierter Mock-Snapshot und 401 ohne Auth im echten Container erfolgreich geprüft.
- Arduino-CLI 1.2.2, Core 2.0.17: ILI9341-Sketchexport aus derselben Firmware erfolgreich gebaut (999.617 B Flash, 50.456 B statisches RAM beim Zwischenstand). ST7789-Prüfung läuft.
- Reproduzierbare Python-/npm-Lockfiles, Bedien-/Flash-/TLS-/Synology-/Datenschutzhinweise und Backlog angelegt.
- Neues USB-Gerät /dev/cu.usbserial-110: CH340 (1A86:7523), ESP32-D0WD-V3 rev3.1, 4 MiB Flash bestätigt. LCD-/PCB-Revision laut Nutzer noch unbekannt; kein Firmware-Upload.
- Sicherung bei 460800 Baud fehlgeschlagen (Serial Noise), bei 230400 nach 22% beschädigtes Paket; keine erfolgreiche Sicherung behauptet. Dritter Leseversuch bei 115200 läuft; kein Flashinhalt verändert.

### T07 – Softwareintegration verifiziert; Hardware-/Live-Abnahme offen

- **51 Python-Tests bestanden**, dazu host-native C++-Suite für Gesten, Aussetzer, Overlay-Routing, Fokus, Rollover, Vertragsfixtures, Major-Version/HTTP-Live-Ablehnung, Auth-Cache-Löschung, Berlin-Winter/Sommerzeit und 48-/24-h-Warnungen.
- Synthetischer vollständiger App-Server → Provider → Cache → Snapshot-Datenweg geprüft, inklusive Logout ohne alte Daten. Tests verwenden niemals ein echtes Konto.
- Beide PlatformIO-Profile und beide Arduino-CLI-Exporte erfolgreich; letzte Prüfung nach kleinem Auth-/Diagnose-Fix läuft, Ergebnis wird unten ergänzt.
- Dockerimage **linux/arm64** und **linux/amd64** gebaut. Beide Architekturen mit echtem HTTP-Server gegen Health/Auth/Mock-Snapshot geprüft. Compose-Neustart mit erneut erfolgreichem Snapshot geprüft. Codex 0.179.0 im x86_64-Image ausführbar. Synology-DSM selbst nicht getestet.
- Alle temporären Testcontainer gestoppt; Auth-Volume bleibt erhalten. Kein Always-on-Dienst produktiv eingerichtet.
- `uv pip check`: 39 Pakete kompatibel. Gemeinsames Entwicklungs-Lockfile berücksichtigt PlatformIOs Click <8.1.8. Compose-Konfiguration gültig.
- Bekannte nicht funktionale Warnungen: Starlette/TestClient-Deprecation bzgl. AnyIO BlockingPortal; TFT_eSPI meldet erwartungsgemäß fehlenden eigenen TOUCH_CS, da separater XPT2046-Treiber genutzt wird.
- **Originalflash gesichert:** `secrets/dj28-original-2026-12-18.bin`, 4.194.304 Byte, Mode 0600 im ignorierten 0700-Verzeichnis. Dritter Leseversuch bei 115200 erfolgreich; anschließend `esptool verify_flash` gegen Board: **verify OK (digest matched)**. SHA256: `b42913d275cd3752b7f7d76b52ae3d7d39f02a02dd634420844333fc97fe6927`. Sicherung ist potentiell sensibel, nicht veröffentlichen.
- **Kein Firmware-Upload, Full-Chip-Erase, eFuse-Eingriff oder echter Login.** Board nach Leseprüfung durch esptool regulär zurückgesetzt.

## Offene echte Abnahmen

1. Platinenaufdruck/LCD-Revision E32R28T vs. E32R28T-1 bestimmen. ESP32-/Flashdaten allein identifizieren den LCD-Treiber nicht. Erst dann zutreffendes Profil hochladen.
2. Farben, Orientierung, Fontmetriken/Clipping, Kalibrierung, Druckschwelle, alle Ecken und je 20 Swipes auf echtem DJ-28 abnehmen; Mock-Fotos dokumentieren.
3. WLAN/TLS/NTP am Gerät, falsche CA, Bridge-/WLAN-Ausfall und Reconnect, Power-Cycle/Persistenz prüfen. Lokale Softwaretests ersetzen diese Schritte nicht.
4. Zwei Stunden Hardware-Dauerlauf mit Heap-Protokoll; bisher kein solcher Test durchgeführt.
5. Nutzer führt dedizierten echten ChatGPT-Login durch; Quote, Credits und Resetguthaben mit Usage Settings vergleichen. Keine echten Resets einlösen. Positive Resetfälle nur mit Fixtures bestätigt.
6. Erlaubtes Hosting und Netz-/TLS-Erreichbarkeit für Büro festlegen. Keine Firewall-/VPN-/Firmenkontoänderung vorgenommen.

## Startbefehle

```sh
# Tests / beide Profile
scripts/test.sh
.venv/bin/pio run -d firmware -e dj28-ili9341 -e dj28-st7789
# Lokale Mock-Bridge (individuelles Secret vorher mit scripts/init_secret.py)
PYTHONPATH=bridge DJ_PROVIDER=mock DJ_TOKEN_FILE="$PWD/secrets/device-token" .venv/bin/uvicorn app.main:create_app --factory --host 127.0.0.1 --port 8742 --no-access-log
# Mock-Container
# Dateisecret muss für UID 10001 lesbar sein, siehe SECURITY.md.
docker compose up -d
# Nur im eigenen Terminal und auf expliziten Anmeldewunsch:
PYTHONPATH=bridge DJ_CODEX_BIN="$PWD/tools/node_modules/.bin/codex" DJ_CODEX_HOME="$HOME/.deskjockey-auth/work" .venv/bin/python -m app.admin login
```

Uploadbefehle und Hersteller-/Kalibrierprüfung: HARDWARE.md. Alle Funktionen, die ein echtes Board/Konto brauchen, bleiben bis zu dokumentierter Abnahme offen. T08–T12 sind Backlog/Schnittstellen; nicht zusätzlich implementiert. Kein Commit erstellt.

### Abschluss der Implementierung
T00–T07 sind als MVP-Software umgesetzt; die offenen echten Abnahmen oben sind ausdrücklich nicht bestanden. Der Statusverlauf enthält Zwischenstände; die abschließende Build-/Testübersicht folgt zuletzt. Die ursprüngliche Auftragsdatei ist unverändert erhalten. Keine weiteren Integrationen oder Konten eingerichtet.

### Abschließender verifizierter Stand

- PlatformIO **beide Profile bestanden**: ILI9341 1.027.721 B Flash, ST7789 1.027.665 B Flash; jeweils 50.568 B statisches RAM. Das ist keine Messung des freien Laufzeit-Heaps.
- 51 Python-Tests und native C++-Suite grün. Fixtures werden auf beiden Seiten geprüft; Geräte-HTTP 401/403 erzeugt einen leeren Authzustand statt alter Kontowerte.
- Originalflash per Prüfsumme gegen das Board verifiziert. Es wurde ausschließlich gelesen; keine neue Anwendung installiert.
- Maschinenlesbare Prüfgrenzen, Firmware-Prüfsummen und zentrale Quellstand-Hashes: `docs/verification.json`.
- Generiertes Geräte-Secret auf Vorkommen in allen nicht ignorierten Repository-Dateien geprüft: kein Treffer. Buildartefakte, Auth, Backup und lokale Konfiguration ignoriert.

- Abschließender Arduino-CLI-Build aus aktuellem Quellstand ebenfalls für **beide Profile bestanden**: ILI9341 1.004.321 B / ST7789 1.004.269 B Flash, jeweils 50.456 B statisches RAM. Damit sind beide vorgesehenen Buildwege geprüft.

## DJ-28 Bring-up – Controller identifiziert, Flashen autorisiert

Der Nutzer hat Untersuchung und Flashen des angeschlossenen USB-Geräts ausdrücklich erlaubt. Vor dem Schreiben wurde die 4-MiB-Originalsicherung erneut gegen den aktuellen Flash geprüft: Digest stimmt überein.

Die LCD-Kennung wurde ohne Installieren einer Diagnose-Firmware über den ESP32-ROM-Bootloader und die dokumentierten LCD-GPIOs gelesen. Sequenzielle Leseversuche lieferten Nullen; der indizierte Read von Register D3 lieferte **41 00 93 41**. Die Controllerkennung **93 41 identifiziert ILI9341**. Damit passt `dj28-ili9341`; die genaue aufgedruckte PCB-Revisionsnummer bleibt unbekannt und ist davon getrennt zu behandeln. Rohwerte und Methode: `docs/lcd-probe.json`, reproduzierbar mit `scripts/probe_lcd.py`.

Zusätzliches Testprofil `dj28-ili9341-mock`: erzwingt lokale Mock-Daten und ausgeschaltetes WLAN, unabhängig von möglicherweise gespeicherter Netzwerk-Konfiguration. USB-Status `s` zeigt ausschließlich technische Diagnosewerte; Kalibrierung meldet Zielpunkt/Fertigstellung seriell. Upload läuft mit 115200 Baud; Ergebnis und erster Gerätetest werden nach Abschluss ergänzt.

### Erster echter Gerätetest bestanden

- `dj28-ili9341-mock` erfolgreich mit 115200 Baud aufgespielt; esptool verifizierte die Prüfsummen der geschriebenen Bereiche. Kein Full-Chip-Erase, keine eFuses. Die Originalkopie bleibt geschützt erhalten.
- Serielle Startmeldung: **ILI9341, 320×240, MOCK, Kalibrierung erforderlich**. Firmware-Upload und Boot sind damit tatsächlich am angeschlossenen Gerät geprüft.
- Nutzer bestätigt: **fünf Punkte angetippt, Mock-Anzeige sichtbar**. Firmware meldet anschließend **saved and validated**, Status `calibrated=true`.
- Im 100-s-USB-Protokoll nachgewiesen: Theme 0 → 1 → 0, Seite Codex → Fokus, Fokus anschließend paused (State 2). Dies sind reale Touch-Aktionen des Nutzers, keine simulierten Eingaben.
- Heap nach Kalibrierung in den Stichproben stabil bei **297.396 B**, Min-Free-Heap **291.516 B**. Beobachtete Laufzeit knapp 100 s; daraus folgt keine bestandene Zweistunden-Abnahme.
- Belege: `docs/mock-device-test.json`. Die Start-/Statusdiagnostik enthält ausschließlich technische Werte und keine Zugangsdaten/Kontoinhalte.
- Softwaretests nach Änderungen: weiterhin 51 Python-Tests und native C++-Suite grün; beide regulären Displayprofile erneut erfolgreich gebaut. Das neue Mock-Profil ist zusätzlich tatsächlich hochgeladen und gestartet.

Die vorherigen Aussagen „kein Upload / LCD unbekannt“ beschreiben die damaligen Zwischenstände. Aktuell ist der ILI9341-Controller identifiziert, die Mock-Firmware installiert und der erste Display-/Touch-/Bedien-Smoke-Test bestanden. Exakte aufgedruckte PCB-Revisionsnummer, vollständiger Farb-/20-Swipe-Test, Power-Cycle, WLAN/TLS/Live-Konto und Zweistundenlauf bleiben davon getrennt.

- **Regulärer Neustart ebenfalls bestanden:** gespeicherte Kalibrierung ohne erneute Zielabfrage, letzte Fokus-Seite und deren Retro-Theme erhalten, Fokus wie vorgesehen Idle. `docs/mock-restart-test.json` enthält vier übereinstimmende Statusabfragen. Dies war ein RTS-Hardware-Reset, kein abgezogener USB-/Stromausfalltest.

## Display-Blinken – Firmwarekorrektur

- Nutzer meldet Blinken und liefert 4,35-s-Video sowie Platinenfoto. Im Foto steht lediglich „2.8 LCD Display / ESP32-32E 240x320 / Resistance Touch“; kein eindeutiger E32R28T-/E32R28T-1-Aufdruck. Die zuvor ausgelesene ILI9341-Kennung bleibt die Auswahlgrundlage.
- Video über Video Understanding geprüft (ohne Tonspur): bei ca. 0,75 s und 1,75 s verschwinden Teile der oberen Beschriftung, dazwischen ist sie vollständig. Das passt zum Code: bisher erzwang die Loop jede Sekunde einen kompletten Direkt-Redraw mit vorherigem Löschen des LCD.
- Korrektur: kompletter Frame wird in einem einmalig angelegten **320×240-RGB332-Sprite (76.800 B Pixelpuffer)** gezeichnet und erst fertig auf das LCD übertragen. Zwischenzustände/Löschflächen bleiben im RAM. Statische Ansichten aktualisieren nur nach Änderungen; sichtbare Zeitinformationen weiterhin bis zu einmal pro Sekunde. Fokus-Ende invalidiert die Anzeige sofort.
- USB `s` ergänzt DJ_RENDER: Anzahl übertragener Frames, Pufferstatus und Zeichen-/Übertragungsdauer. Keine Frame-Allokation in der Loop. Bei fehlgeschlagenem Puffer gibt es eine einmalige sichtbare Fehleranzeige und Diagnose statt undefinierter Zeichenzugriffe.
- Regressionstest: unveränderte Mock-Ansicht bleibt im simulierten 60-s-Lauf bei genau einem Frame; Gesten/Datenänderungen zeichnen sofort neu, Timer-Ansichten laufen weiter, millis-Überlauf geprüft. 51 Python-Tests und native C++-Suite grün.
- Korrigierter Mock-Build/Upload und visueller Nachtest laufen; Ergebnisse werden ergänzt. Keine Änderung der identifizierten LCD-Pin-/Treiberkonfiguration oder Backlight-PWM auf Verdacht.

### Flicker-Korrektur auf dem Gerät geprüft

- Korrigiertes `dj28-ili9341-mock` erfolgreich hochgeladen, alle geschriebenen Bereiche durch esptool verifiziert. Exaktes Upload-Artefakt unter `.build/flash-artifacts/deskjockey-dj28-ili9341-mock-flicker-fix.bin` gesichert; Prüfsumme in verification.json.
- Boot mit gespeicherter Kalibrierung erfolgreich. `buffer_ready=true`, RGB332/76.800 B Pixelpuffer, freier Heap **220.272 B**, Minimum **214.392 B** in den bisherigen Stichproben.
- Unveränderte Mock-Seite: über eine Minute steigende Uptime, aber **Frame-Zähler unverändert 1**. Die vorherige 1-Hz-Neuzeichenschleife ist am echten Board nicht mehr aktiv. Erste vollständige Zeichen-/Übertragungsdauer ca. **59,6 ms**.
- Beide regulären PlatformIO-Profile erneut erfolgreich gebaut. Arduino-Exporte und abschließende visuelle Rückmeldung werden separat ergänzt.
- Sichtbare Behebung beim Countdown/Seitenwechsel wurde beim Nutzer angefragt und wird nicht aus dem Frame-Zähler allein als bestanden behauptet. Zweistunden-Dauerlauf sowie Live-Netzwerk bleiben weiterhin offen.

### Visuelle Bestätigung der Korrektur

- Nutzer bestätigt ausdrücklich: **„Anzeige und Countdown bleiben stabil“**. Die Blinkkorrektur ist damit auch visuell am Gerät abgenommen.
- Im 100-s-Protokoll bleibt die statische Mock-Seite rund 88 s bei einem Frame. Danach sind ein realer Seitenwechsel sowie der laufende Fokus mit weiteren gepufferten Frames sichtbar; Heap in allen Stichproben unverändert 220.272 B. Maximale gemessene Renderdauer ca. 59,6 ms.
- Beide Arduino-CLI-Exporte nach der Korrektur erfolgreich gebaut; gemeinsamer Firmwarequellcode und neuer RenderClock-Header werden korrekt exportiert. 51 Python-Tests und native C++-Suite grün, beide regulären PlatformIO-Profile gebaut, Mock-Profil tatsächlich geflasht und geprüft.
- Damit ist der gemeldete Blinkfehler behoben. Vollständiger Zweistunden-, Farb-/20-Swipe- und Live-Netzwerk-Test bleibt im separaten Abnahmeplan offen.

## WLAN und eigenständige Kontodaten – Architektur geändert

Der Nutzer hat ausdrücklich aktuelle Codex-Daten ohne laufende Bridge sowie WLAN-/Anmeldestart auf `deskjockey.local` gewählt. Neue verbindliche Entscheidungen und Sicherheits-/Kompatibilitätsgrenzen stehen in `docs/ARCHITECTURE-UPDATE.md`; die bisherige Bridge bleibt optional.

Implementiert: neuer Standalone-Build, native HTTPS-Webeinrichtung, temporärer WPA2-Setup-AP, physische PIN-Freigabe/CSRF/Host-/Origin-Prüfung, persistente WLAN-Konfiguration, RAM-only Device-Code-/OAuth-/Refresh-Ablauf und direkter read-only Usage-/Resetprovider. Keine bestehenden Codex-Sessions benutzt, keine Anmeldeanfrage automatisch beim Boot. Der Nutzer startet die Anmeldung selbst in der Weboberfläche.

Erste Standalone-Builds erfolgreich (ca. 1,195 MB Flash, 51,4 kB statisches RAM), Mapper nativ geprüft. Ablaufwerte/Bezeichnungen aus Codex 0.179.0 gegengeprüft; Resetcount wird nicht aus der Anzahl sichtbarer Zeilen abgeleitet. Lokale Geräte-TLS-Identität und öffentliches Root-Bundle erzeugt; kein OS-Vertrauensspeicher geändert. Upload/Hardware-Web-/WLAN-/Live-Login-Abnahme laufen und werden nach tatsächlichem Ergebnis ergänzt.

### Native Webeinrichtung am Gerät

- Standalone-Build erfolgreich hochgeladen; esptool verifizierte alle geschriebenen Bereiche. Boot mit `source=live/setup`, gespeicherter Kalibrierung, aktivem WPA2-Setup-AP. Kein automatischer OpenAI-Login.
- Der Nutzer bestätigt: **„WLAN eingerichtet, deskjockey.local erreichbar“**. WLAN-Passwort wurde privat in der HTTPS-Weboberfläche eingegeben, nicht in Chat/Logs.
- Erster gemessener Betrieb: ca. 113 kB freier Heap ohne aktiven TLS-Browser; mit TLS-Verbindung ca. 68 kB, Min-Free-Heap bis 43,6 kB. Messwerte sind ein kurzer Bring-up, kein Dauerlauf.
- Unter eingehendem TLS wurde eine längere UI-Verzögerung gemessen. Deshalb HTTPS-Server auf Core 0 fixiert; TFT/Touch bleiben auf Core 1. Antworten schließen außerdem die TLS-Verbindung kontrolliert, damit der eine begrenzte Serversocket nicht durch einen Browser dauerhaft belegt bleibt. Erster paralleler curl-Test bekam Transport-Resets; dies wird nicht als bestandene Web-API-Abnahme ausgegeben. Nachtest nach Korrektur folgt.
- Vor echter Anmeldung wird diese Korrektur aufgespielt; WLAN-NVS/Kalibrierung und Geräte-TLS-Identität bleiben erhalten. Nutzeranmeldung und tatsächlicher Abruf der Accountdaten noch offen.

### WLAN-Wiederanlauf und HTTPS-Zugriff geprüft

- Nach einem Firmware-Neustart trat zunächst ein tatsächlicher Verbindungsfehler auf. Der Stand wurde nicht als live-fähig abgeschlossen. WLAN-Ereignisdiagnose, kontrollierte Reconnects, Read-back der gespeicherten WLAN-Konfiguration sowie ein zeitlich begrenzter Setup-AP als Rückweg ergänzt. Die zweite Treiber-Persistenz ist deaktiviert; die eigene NVS-Konfiguration bleibt maßgeblich. WiFi-Modem-Sleep ist für den USB-Desktopbetrieb deaktiviert.
- Nach der Korrektur: **WLAN automatisch verbunden, WL_CONNECTED=3, Fehlergrund 0, NTP-Uhr synchron**. Keine erneute Passworteingabe war nötig. Die Diagnose enthält nur Status/Grund und Feldlängen, keine SSID oder Passwortinhalte.
- mDNS-Adresse passt laut ARP zur zuvor festgestellten ESP32-MAC. HTTPS-Handshake mit lokaler CA und Hostnamenprüfung erfolgreich. Die lokale Webseite liefert HTTP 200. Der CLI-Nachtest nutzt P-256; die langsame P-521-Aushandlung des CLI-Defaults hatte zuvor Timeouts verursacht. Keine TLS-Prüfung abgeschaltet.
- **Sechs echte Webtests bestanden:** Setupseite 200; Status ohne Pairing 403; Konfiguration ohne Pairing 403; Login ohne Pairing 403; fremder Origin beim Pairing 403; fremder Host 403. Belege: `docs/standalone-web-tests.json`.
- Nach Pinning des HTTPS-Servers auf Core 0 bleibt die höchste bisher gemessene Zeichen-/Übertragungsdauer bei ca. 75 ms statt des früher beobachteten Sekunden-Ausreißers. Belege: `docs/standalone-recovery-test.json`.
- Die persönlichen OpenAI-Anmeldeschritte werden vom Nutzer in der offiziellen Oberfläche vorgenommen. Zum jetzigen Prüfzeitpunkt noch keine erfolgreiche echte Accountmessung behauptet.

### Abschluss der Build- und technischen Vorprüfung

- Arduino-CLI-Export des Standalone-Profils erfolgreich: 1.173.261 B Flash, 51.296 B statisches RAM. Der Export enthält die verschachtelten Netzwerkquellen und deren Include-Pfad korrekt. Private Geräte-TLS-Schlüssel bleiben ausschließlich in ignorierten lokalen Artefakten.
- 51 Python-Tests und beide nativen C++-Suiten bestanden; die beiden regulären PlatformIO-Profile ebenfalls erfolgreich gebaut.
- Technische Beobachtung über rund 30 Minuten: letzter Status mit WLAN verbunden und Uhr synchron, 109.512 B freier Heap, Minimum 42.756 B, maximale Renderdauer 74.893 µs. Kein Ersatz für die offene Zweistunden-Abnahme und keine Bestätigung echter Kontodaten.
- Browserprüfung erreicht die Warnung zum selbstsignierten Gerätezertifikat. Diese muss der Nutzer selbst anhand des Gerätefingerabdrucks bestätigen. Persönliche ChatGPT-Anmeldung und Abnahme von Limits, Credits und Reset-Guthaben bleiben offen. Für diesen Schritt kein weiterer Flash oder Neustart vorgesehen.

### Echte Anmeldung gemeldet – Live-Abnahme noch blockiert

- Nutzer meldet abgeschlossene ChatGPT-Anmeldung. Kein Geräte-Neustart und kein erneuter Upload durchgeführt; die RAM-Anmeldung bleibt erhalten.
- Native Mapper-Suite erneut bestanden; Zuordnung der Zeitfenster, Restprozente, Credits und Reset-Anzahl im Direktpfad geprüft. Lokal kein Bridge-Listener auf Port 8742 und keine laufenden Docker-Container festgestellt. Das allein beweist noch nicht den aktuell gewählten Gerätemodus.
- Verfügbare Browserseite steht weiterhin an der lokalen Zertifikatswarnung und hat keine zugängliche PIN-freigegebene Sitzung. Deshalb noch keine Kontowerte, Aktualisierung oder direkte Datenquelle am laufenden Gerät bestätigt. Beleg: `docs/live-account-check.json`. Zur Abnahme muss dieser Browser einmal am Gerät freigegeben werden; eine erneute ChatGPT-Anmeldung ist dafür nicht vorgesehen.

## Browser-Verbindungsabbrüche – Korrektur vom 19.12.

- Nutzer meldet wiederholt „Failed to fetch“ und autorisiert Firmwareänderung/Upload. Tatsächliche Verbindungsabbrüche bei Pairing/Status per verifiziertem HTTPS reproduziert; andere Requests liefern zwischendurch 200/403. Kein pauschales Abschalten der Zertifikatsprüfung.
- Im bisherigen Server: nur ein TLS-Socket mit LRU-Verdrängung, dazu asynchrones Schließen per Dateideskriptor. Im Browser: starres Fünfsekunden-Polling auch während anderer Requests. Diese Kombination ermöglicht Abbrüche bei parallelen/langsamen Anfragen.
- Server auf zwei TLS-Sockets erweitert und Antworten im jeweiligen Requestpfad synchron beendet. Webseite serialisiert sämtliche Requests, startet Folgepoll erst nach Abschluss, setzt 20-s-Abbruchgrenze und verlangsamt Wiederholungen bei Verbindungsfehlern. Zustandsändernde Aktionen werden bei unklarem Ausgang nicht automatisch wiederholt; Fehlermeldung verständlich auf Deutsch.
- Regressionstest führt den tatsächlich eingebetteten JavaScript-Code mit verzögertem/fehlgeschlagenem Fetch aus: maximal eine Anfrage gleichzeitig, kein Poll während offenem Request, kein automatisches Wiederholen einer Mutation. Zusammen mit 51 Python-Tests und beiden nativen C++-Suiten bestanden.
- Standalone-PlatformIO und Arduino-CLI-Export erfolgreich gebaut. Board-MAC unter neuer USB-Adresse `/dev/cu.usbserial-10` abgeglichen; Firmware erfolgreich hochgeladen und Schreibprüfsummen verifiziert. WLAN/Kalibrierung erhalten. Neue reine Statusdiagnosen: angemeldet, Direktmodus, gültige Live-Daten, letzter Dienst-HTTP-Status; keine PINs, Codes, Tokens oder Kontowerte im USB-Protokoll.
- Nach Boot WLAN wieder verbunden und Uhr synchron. Paralleler HTTPS-Gerätetest läuft; Ergebnis wird ergänzt. Durch den autorisierten Neustart ist die RAM-Anmeldung verloren; Nutzer zur erneuten Anmeldung in der Weboberfläche aufgefordert. Echte Kontodaten weiter erst nach erfolgreicher Beobachtung abnehmen.

### Weitere Gerätetests und bestätigte Hostnamenkorrektur

- Erster Versuch mit zwei TLS-Kontexten bestand nur 2/24 parallele Requests, der zweite 4/8; ausdrücklich keine erfolgreiche Web-Abnahme. Auf DJ-28 bleibt deshalb wieder nur ein TLS-Kontext aktiv. Neue TCP-Verbindungen warten bei vollem Pool im Backlog, LRU-Verdrängung ist deaktiviert. Spekulative Browser-Verbindungen ohne HTTP-Anfrage werden nach zwei Sekunden beendet, damit sie den einzigen Slot nicht unbegrenzt blockieren. TLS-Bibliothek/Zertifikatsprüfung bleiben unverändert.
- Danach zunächst 7/8 Requests erfolgreich, weiterer Test weiterhin mit Abbrüchen und längeren Ausfällen. Belege der Zwischenstände bleiben in `docs/fetch-fix-web-tests-*.json` erhalten. Kein Fehler wird durch einen bloßen HTTP-Status ohne vollständig empfangenen Body als bestanden gezählt.
- Nutzer meldet zurückgesetzten Hostnamen. Tatsächlicher Fehler gefunden: Arduino-ESP32 2.0.17 übernimmt den zwischengespeicherten Hostnamen in `WiFi.mode()`. DeskJockey setzte ihn bisher danach. Reihenfolge korrigiert: Hostname vor WLAN-Aktivierung setzen. Über `esp_netif_get_hostname` am echten Station-Interface geprüft; USB meldet `hostname_ok=true`. mDNS ist ebenfalls registriert.
- WLAN-Zugangsdaten blieben erhalten. Ein Neustart zeigte zunächst Fehler 202 (AUTH_FAIL), anschließend automatische Verbindung nach ca. 16 s und NTP-Synchronisierung. Das ist keine Aufforderung, ein Passwort als falsch anzunehmen oder WLAN-Sicherheitsregeln abzuschalten.
- Trotz intern gemeldetem WL_CONNECTED gab es bei einem weiteren Ausfall auch 100 % Pingverlust vom Rechner zum Gerät. Die stabile Web-/Netzwerk-Abnahme ist daher weiter offen. Zusätzliche USB-Diagnosen für tatsächliche IPv4-Adresse, RSSI, Kanal und größten freien Heapblock werden aufgespielt, um Adress-/Funkprobleme von HTTP/TLS zu trennen.
- Status-Overlay im Standalone-Modus nennt nun die tatsächliche Quelle „Direkt / ohne Bridge“, statt irreführend einen Bridge-Status anzuzeigen. Neue Anmeldung erst nach abgeschlossenem Nachtest; die frühere Aufforderung während noch nötiger Firmware-Neustarts war verfrüht.

### TLS-Abbruchursache eingegrenzt

- Neue Diagnose belegt richtige lokale Station-IP, tatsächlichen Hostnamen deskjockey und funktionsfähigen Datenverkehr: 10/10 Pings ohne Last, 40/40 unter HTTPS-Last. Damit waren die früheren Komplettausfälle nicht allein ein TLS-Befund; bei Neustarts zunächst den tatsächlichen WLAN-Wiederanlauf abwarten.
- Trotz erfolgreicher Einzelabrufe noch 11/12 Webrequests im gemischten Test und 17/20 im weiteren Paralleltest. Diese Stände sind weiterhin keine stabile Web-Abnahme.
- Numerische ESP-TLS-Fehler gezielt erfasst, ohne rohe Logtexte/Kontodaten: `-0x7F00` = `MBEDTLS_ERR_SSL_ALLOC_FAILED`, gefolgt von `0x8017` = TLS-Setup fehlgeschlagen. Das ist ein belegter Speicherallokationsfehler vor dem eigentlichen Handshake. Belege: `docs/tls-diagnostic-device-test.json`, `docs/tls-diagnostic-web-tests.json`.
- Abhilfe in Arbeit: Direct-Worker-Stack 24 → 16 KiB, HTTPS-Stack 12 → 10 KiB (ESP-IDF-Standard). Dadurch 10 KiB mehr RAM verfügbar; niedrige freie Stackstände werden separat gemessen. Keine Änderung an TLS-Recordgrößen, Zertifikatsprüfung, Kryptografie oder flimmerfreiem 76.800-B-Pixelpuffer. Nachtest nach verifiziertem Upload folgt.

### Pixelpuffer für Standalone-TLS verkleinert

- Stackreduktion allein genügte nicht: weiterer Paralleltest 16/24 mit erneut belegtem SSL_ALLOC_FAILED. Ursache damit nicht als behoben ausgegeben.
- Standalone nutzt nun vier gepufferte 320×60-RGB332-Streifen statt eines 320×240-Puffers. 256 Farben und UI-Zeichenbefehle bleiben erhalten, Pixel-RAM sinkt von 76.800 auf 19.200 B. Vollständig gezeichnete Streifen werden in normaler Bildschirmreihenfolge übertragen; das LCD wird nie zwischen Löschen und Textaufbau gezeigt. Bridge-/Mock-Profile behalten den bisherigen Vollbildpuffer.
- Eingebauter Hardware-Rendervergleich vor WLAN-Start: 18 Ansichten mit Themes, Fokuszuständen, allen Overlays, Farbtest und Kalibrierzielen werden zunächst im bisherigen Vollbildpuffer und danach gestreift gerastert. Vergleich aller 4.320 Zeilenprüfsummen; kein Push von Probe-Daten auf das LCD. Referenzpuffer/Prüfsummen werden vor WLAN vollständig freigegeben. Ergebnis wird erst aus echtem USB-Protokoll abgenommen.
- Wiederholter Upload und anschließender TLS-/Speicher-/Rendernachtest laufen. Tatsächlich nutzbarer größter Heapblock wird nun mit INTERNAL|8BIT gemessen, damit reine 32-Bit-IRAM-Blöcke den TLS-Befund nicht verfälschen.

### Gestreiftes Rendering und TLS-Nachtest bestanden

- Erfolgreicher Upload mit verifizierten Schreibprüfsummen. Geschütztes exaktes Artefakt aktualisiert; Prüfsumme in verification.json.
- Echte Startmeldung: **checked=true, scenes=18, row_mismatches=0, buffer=19200**. Alle 4.320 Zeilenprüfsummen stimmen mit dem bisherigen Vollbildrasterizer überein. Kein Probe-Kontoinhalt wurde auf das LCD übertragen.
- Anschließend **24/24 vollständige HTTPS-Anfragen mit zwei parallelen Clients bestanden**. Kein SSL_ALLOC_FAILED in diesem Lauf. Ein separat beobachteter Client-Fatal-Alert wird nicht als Speicherfehler gezählt; die 24 geprüften Requests validierten jeweils Gerätezertifikat und Hostnamen. Belege: `docs/banded-tls-web-tests.json`, `docs/banded-tls-device-test.json`.
- Tatsächlicher Station-Hostname korrekt; gespeichertes WLAN verbunden, NTP synchron, Direktmodus aktiv. Letzte technische Stichprobe: Heap 173876 B, Minimum 98680 B, größter nutzbarer 8-Bit-Block 110580 B; Stackreserven Worker 13764 B, HTTPS 6492 B. Das prüft bisher eingehendes TLS; die spätere OAuth-/Usage-Last bleibt separat abzunehmen.
- Native Zeichen-/Übertragungsdauer bisher maximal ca. 79 ms. Pixelidentität ist geprüft; Nutzer zur erneuten visuellen Bestätigung und persönlichen Anmeldung aufgefordert. Erst nach echter neuer Anmeldung werden Kontowerte als verifiziert markiert.
- Arduino-CLI-Standalone-Build erfolgreich: 1.181.833 B Flash, 51.312 B statisches RAM. Kein weiterer Neustart/Upload für den aktuellen Login-Nachtest vorgesehen.

## Neustart beim ChatGPT-Anmeldestart

- Nutzer meldet Einrichtung von vorn und Browserabmeldung beim Klick auf „Mit ChatGPT anmelden“. USB bestätigt Panic-Abbruch mit beschädigtem Backtrace und anschließendem SW_CPU_RESET. Das verwirft die ausschließlich im RAM gehaltene Websitzung. Kein bloßer PIN-/Cookie-Timeout.
- Vorherige 24/24 Webtests prüften den eingehenden HTTPS-Server, nicht den ausgehenden Auth-Aufruf; die erfolgreiche Webtransport-Abnahme wird nicht als OAuth-Abnahme ausgegeben.
- Reproduzierbarkeit ergänzt: physischer USB-Befehl `l` startet denselben offiziellen Device-Code-Ablauf, ohne PINs, OAuth-Codes, Tokens oder Kontowerte seriell auszugeben. Der USB-Monitor kann dies mit `--begin-login` einmal nach WLAN-/NTP-Bereitschaft auslösen. Keine automatische Anmeldung bei normalem Geräteboot.
- Begrenzte Transport-Stufenmarker mit freiem Heap/Stack sowie Erfassung von Panic-/Stack-Fehlermeldungen ergänzt. Keine URLs, Header oder Antwortinhalte im Diagnoseprotokoll. Diagnosebuild und gezielter Anmeldestart-Test laufen.

### Watchdog als Absturzursache reproduziert

- Physischer USB-Anmeldestart reproduziert den Absturz ohne Web-PIN oder Browseraktion: Transport erreicht `init`, `trust-ready`, `send`; danach Task-Watchdog und CPU-Reset. Die Panic-Adresse 0x400fb914 wurde mit dem exakt geflashten ELF als `task_wdt_isr` adressiert. Stack vor TLS weiterhin ca. 13 kB frei, keine erfasste Stack-Overflow-Meldung.
- IDF überwacht IDLE0 mit fünf Sekunden Timeout. Bisher liefen TLS-Worker auf Priorität 1 und HTTPS-Server auf Priorität 5. Längere synchrone TLS-Rechenarbeit kann damit den Idle-Task auf Core 0 verdrängen.
- Beide Hintergrund-TLS-Tasks auf `tskIDLE_PRIORITY` gesetzt. FreeRTOS kann den überwachten Idle-Task weiter einplanen; Watchdog weder abgeschaltet noch abgemeldet oder verlängert. Keine Änderung an TLS-Algorithmen, CA-Bundle, Zertifikatsprüfung oder Benutzeranmeldung.
- Fix gebaut; 51 Python-Tests, beide nativen C++-Suiten, JavaScript-Transporttest und Arduino-CLI-Standalone-Build erfolgreich. Upload und derselbe echte ausgehende Device-Code-Test werden anschließend geprüft. Noch keine erfolgreiche OAuth-/Live-Daten-Abnahme behauptet.

### Prioritätskorrektur verhindert den Neustart

- Derselbe echte USB-Anmeldestart läuft nach der Prioritätskorrektur bis zum Rückgabepfad durch; kein neuer Watchdog-/CPU-Reset im Testfenster. Worker-Stackreserve nach TLS 9.348 B, also kein Nachweis eines Stack-Overflows.
- Der erste Aufruf endet allerdings mit Transportfehler nach dem bisherigen 12-s-Handshake-Limit. Anmeldung deshalb noch nicht als funktionsfähig markiert. Beleg des Zwischenstands: `docs/login-watchdog-fix-timeout12-device-test.json`.
- Das begrenzte Handshake-Fenster auf 30 s gesetzt; TCP-/HTTP-Lesezeitlimits und Zertifikatsprüfung bleiben aktiv. Abschlussdiagnose enthält zusätzlich Dauer und numerischen TLS-Fehler, niemals Antworttext oder Anmeldecode. Neuer Upload und tatsächlicher Gerätecodeabruf folgen.

### Echter OpenAI-Gerätecode erfolgreich abgerufen

- Mit aktivem Watchdog und 30-s-Handshake-Fenster liefert der tatsächliche ESP32-Aufruf HTTP 200 nach 13.868 ms. Anschließendes Polling liefert erwartetes HTTP 403 (noch keine persönliche Bestätigung), ebenfalls ohne Neustart. Das erklärt den früher zu kurzen 12-s-Grenzwert.
- Acht zusätzliche verifizierte HTTPS-Webanfragen während ausgehender Anmeldung bestanden. Worker-Stackreserve ca. 9 kB; Browser- und OAuth-Sitzungen werden beim regulären Anmeldestart nicht gelöscht. Neustart blieb im Prüffenster aus. Belege: `docs/login-watchdog-fix-timeout30-device-test.json`, `docs/login-outgoing-concurrent-web-tests.json`.
- Ein weiterer Poll scheiterte mit vorübergehendem TLS-Netzwerkreset (-80). Bisher verwarf dieser Fehler den gerade erhaltenen Gerätecode; die Websitzung blieb bestehen. Polling hält den Code jetzt bei Transportfehlern, HTTP 408/429/5xx innerhalb seiner ursprünglichen 15 Minuten und wartet vor dem Neuversuch mindestens das reguläre Intervall/10 s bzw. Retry-After. Definitive Fehler bleiben Fehler; persönliche Bestätigung bleibt zwingend.
- Eigener nativer Regressionstest für vorübergehende/definitive Fehler, Retry-After, unveränderte Ablaufzeit und millis-Rollover bestanden. Restzeit im Webzustand wird bei Ablauf auf null begrenzt, statt unterzulaufen. 51 Python-Tests sowie C++-/JS-Suiten erneut grün. Neue Firmware wird anschließend aufgespielt und derselbe echte Anmeldestart geprüft.

### Anmeldestart und Wiederaufnahme am Gerät bestanden

- Abschließender Build verifiziert geflasht. Tatsächlicher Gerätecodeabruf erneut HTTP 200, TLS ohne Fehler, 12.562 ms; Stackreserve 9.140 B. Der normale Boot startet weiterhin keine Anmeldung, nur der ausdrücklich ausgelöste USB-Test.
- Im selben Lauf folgt ein echter Netzwerkreset (-80). Der gültige Gerätecode bleibt erhalten; anschließend mehrere HTTP-403-Polls als erwarteter Status „noch nicht bestätigt“. Kein zweiter Anmeldestart, kein Watchdog-/CPU-Reset. Die vorübergehende Störung ist damit auch am echten Gerät überstanden, nicht nur im nativen Test simuliert.
- 8/8 zusätzliche verifizierte Webanfragen während ausgehender Anmeldung bestanden. Technische Diagnose enthält keine PIN, Gerätecodes oder Tokens. Finale Belege: `docs/login-retry-device-test.json`, `docs/login-outgoing-concurrent-web-tests.json`.
- Beide regulären PlatformIO-Profile, Standalone-PlatformIO und Arduino-CLI-Standalone erfolgreich; 51 Python-Tests, C++-/JS-Suiten grün. Exaktes geschütztes Firmwareartefakt und Sourcehashes aktualisiert.
- Nutzer zur Freigabe mit aktueller Display-PIN und persönlichen Bestätigung des bereits vorbereiteten Codes auf der offiziellen Seite aufgefordert. Keine weiteren Uploads/Neustarts für diesen persönlichen Nachtest. Erfolgreicher Codeabruf wird nicht als bereits abgeschlossenes Konto-/Quota-Login ausgegeben.

## Browser-Anmeldung mit kurz laufendem Einrichtungshelfer

- Nutzer hat diese Variante ausdrücklich beauftragt: Browser-Link statt Gerätecode, anschließend Betrieb ohne laufende Bridge. Implementiert als `deskjockey-setup` innerhalb deskjockey-bridge; Starter `scripts/DeskJockey-einrichten.command`, lokale Oberfläche auf 127.0.0.1:8765.
- Eigenes temporäres CODEX_HOME, offizieller Codex 0.179.0 Browser-OAuth mit PKCE/State und Loopback-Callback. Keine Übernahme bestehender Codex-Anmeldungen. Echte Linkerzeugung mit gepinntem Client erfolgreich getestet: auth.openai.com/oauth/authorize, Callback 127.0.0.1/auth/callback, PKCE und State vorhanden. Abbruch beendete Client und entfernte das Profil.
- Neue native HTTPS-Route `/api/helper-login`: PIN-Websitzung/CSRF/Host/Origin erforderlich; begrenzte Tokenübergabe, Empfangs-ID und Verarbeitung im Worker. Erfolgreiche Übernahme setzt und persistiert nur Direktmodus; Tokens bleiben RAM-only. Helper beendet sich erst nach bestätigter Übernahme, löscht sein Profil und widerruft die ans Gerät übergebene Anmeldung nicht.
- Automatisiert 63 Python-Tests bestanden (12 neue Helfertests), beide nativen C++-Suiten und JavaScript-Transporttest grün. Getestet sind Erfolg/Fehler-Bereinigung, Token-Whitelisting, lokale Zugriffsschutzprüfungen, feste OpenAI-Zieladresse, TLS-Verifikation und Übergabebestätigung ohne Replay bei verlorener Antwort.
- Standalone-Firmware erfolgreich geflasht, Schreibprüfsummen verifiziert. Arduino-CLI-Standalone-Build ebenfalls erfolgreich. Geräte-/Web-Nachtest und persönliche Anmeldung werden anschließend ergänzt. Noch keine echte Anmeldung/Quota-Abnahme behauptet.

### Helfer und Geräteschnittstelle bereit für persönliche Anmeldung

- Neue Firmware mit Helferroute erfolgreich gestartet: gespeichertes WLAN verbunden, Uhr synchron, echter Hostname korrekt, Direktmodus aktiv. Rendervergleich weiterhin 18 Ansichten ohne Zeilenabweichung. Keine automatische Gerätecode-Anmeldung bei Boot.
- 4/4 echte HTTPS-Tests bestanden: Setupseite 200; Tokenübergabe ohne Pairing 403; fremder Origin 403; Zustand ohne Pairing 403. Belege: `docs/helper-device-test.json`, `docs/helper-device-web-tests.json`.
- Beide regulären PlatformIO-Profile, Standalone-PlatformIO und Arduino-CLI-Standalone erfolgreich. Aktuelles geschütztes Upload-Artefakt und Sourcehashes aktualisiert. CLI-Smoke-Ergebnis ohne Anmeldelink-Geheimnisse in `docs/helper-cli-smoke.json` festgehalten.
- Helfer tatsächlich auf 127.0.0.1:8765 gestartet, kein LAN-Listener. Persönliche Display-PIN und OpenAI-Anmeldung bleiben der nächste Nutzerschritt. Danach tatsächliche Übergabe, automatisches Ende von Helfer/App Server und selbstständigen Usage-Abruf prüfen. Diese drei Abnahmeschritte sind noch nicht als bestanden behauptet.

- Helferseite im echten Browser geöffnet. Nutzer hat die Geräte-PIN bereits eingegeben: Helper-Phase `browser` bestätigt erfolgreiche echte HTTPS-Gerätefreigabe, CSRF-Auslesen, lokale Abmeldung des alten Device-Code-Versuchs und Erzeugung des offiziellen Browser-Links. Persönliche OpenAI-Bestätigung noch ausstehend; laufender Anmeldeprozess wird nicht für weitere UI-Anpassungen neu gestartet.

### Erste echte Browser-Übergabe und Provider-TLS-Korrektur

- Während des Helferlaufs persönliche Browser-Anmeldung tatsächlich erfolgt: Firmware meldet authenticated=true im Direktmodus. Helfer und Callback haben sich beendet; Ports 8765/1455 ohne Listener und kein temporäres deskjockey-login-Profil mehr vorhanden. Der erste eigenständige Datenabruf scheiterte danach an X.509 (-12288), nicht an fehlender Anmeldung. Kein erfolgreicher Quota-Abruf behauptet. Beleg des Zwischenstands: `docs/helper-handoff-before-tls-fix.json`.
- Öffentliche Serverketten von auth.openai.com und chatgpt.com geprüft. Für die direkten Providerverbindungen nun vollständige, unveränderte Rootzertifikate GTS Root R4 sowie ISRG Root X1/X2 aus dem gepinnten certifi-Store statt des kompakten Callback-Pfads. Standard-mbedTLS-Ketten- und Hostnamenprüfung bleibt erforderlich. Beide Ketten offline mit diesem Rootset erfolgreich geprüft. Die ursprüngliche kompakte Rootmenge bleibt für optionale Bridge-Verbindungen erhalten.
- Neues Firmwareupdate erforderlich, deshalb RAM-Anmeldung verloren. Anschließend echte unauthentifizierte Geräteprobe zum Usage-Endpunkt: **HTTP 401, tls_error=0, 7.624 ms**. Erwarteter Authentifizierungsfehler belegt den nun erfolgreichen verifizierten TLS-Verbindungsaufbau; er wird nicht als Kontodaten-Abnahme ausgegeben. Kein Neustart. Beleg: `docs/provider-pem-device-test.json`.
- 63 Python-Tests und native C++-/JS-Suiten erneut bestanden, beide regulären Profile sowie Standalone-PlatformIO und Arduino-CLI-Standalone erfolgreich. Exaktes Upload-Artefakt/Prüfsummen aktualisiert. Der Helfer protokolliert künftig ausschließlich Abschluss-/Bereinigungsbooleans in .build/setup-helper-result.json, keine Anmeldeinhalte.
- Helfer wird erneut gestartet; die persönliche Anmeldung muss nach dem letzten Firmwareupdate einmal wiederholt werden. Anschließend echte Daten und Weiterbetrieb nach Helfer-Ende prüfen. Keine weiteren Neustarts/Uploads vorgesehen.

### QR-Einrichtung am DJ-28

- Standalone-Build per USB auf ILI9341 installiert, Flash-Hash verifiziert. Gespeichertes WLAN und Uhrzeit bereit, 18 Render-Szenen ohne Zeilenabweichung. Keine neue WLAN-Ersteinrichtung auf diesem Gerät durchgeführt.
- QR-Assistent für temporäres WLAN, lokale HTTPS-Seite und OpenAI-Anmeldung. Das WLAN bleibt gespeichert, der Login bleibt bis zum Neustart im RAM. Die Browseroberfläche bietet standardmäßig die Geräteanmeldung ohne PC-Helfer an.
- Drei PlatformIO-Profile und Arduino-CLI-Standalone kompiliert. 63 Python-Tests sowie C++- und JS-Suiten bestanden. Vier QR-Inhalte aus der Firmware-Rasterung mit synthetischen Modulen zurückgelesen.
- Auf dem Gerät wurde per Touch die Anforderung gestartet. HTTP 200 nach 11,469 s, TLS ohne Fehler. Anzeige vom Nutzer bestätigt. Beim ersten Versuch verweist die OpenAI-Seite auf fehlende Freigabe der Geräteanmeldung durch den Workspace-Admin. Die folgenden HTTP-403-Antworten stammen vom Warten auf die Freigabe. Damit liegt noch keine Aussage zum Usage-Endpunkt vor. Siehe `docs/qr-device-test.json`.

### Lesbarkeit und Wechsel des Gerätecodes

- Der Versuch im privaten Konto führte im Browser zu einer allgemeinen Ablehnung. Das Gerät erhielt beim laufenden Versuch bis zum Neustart nur den Wartestatus HTTP 403. Die lokale Frist von 15 Minuten war noch nicht erreicht. Ein Eingabefehler ist möglich, aus der Diagnose aber nicht nachweisbar.
- Neuer Stand auf dem DJ-28 installiert und Hash verifiziert. Neunstellige Codes werden mit durchgestrichener Null sowie türkisfarbenen Ziffern und weißen Buchstaben dargestellt. „Neuer Code“ ersetzt den ausstehenden Versuch lokal. Bei bereits bestätigter Anmeldung ignoriert der Worker die Erneuerungsanforderung.
- Standalone-Builds in PlatformIO und Arduino CLI sowie Hosttests erfolgreich. Gerätestatus nach dem Update siehe `docs/qr-renew-device-test.json`.

### Direktabruf, Kontoverwaltung und Anzeige

- Vor dem Update beim persönlichen Konto fünf erfolgreiche Direktabrufe mit mindestens einem numerischen Limitwert. Der Zähler stieg bei 229, 361, 488 und zwei weiteren Messzeitpunkten bis 744 Sekunden Laufzeit. USB fragte nur den technischen Status ab. Keine Bridge, kein Login-Helfer, keine Mock-Daten. Beleg in `docs/qr-renew-device-test.json`. Es wurde kein Vergleich mit den Prozentwerten im Browser vorgenommen.
- Neue Firmware mit Pool-NTP, verschlüsselter Speicherung und Kontoverwaltung installiert und verifiziert. Die Titelleiste führt in die Einstellungen. Retro-Design mit eigenem Pixel-Clip und segmentierten Balken, moderne Ansicht mit Zeitfensterkarten. [Simulierte Vorschau mit Beispielwerten](display-preview.png). An der echten Hardware 20 Renderproben ohne abweichende Zeilen. WLAN und NTP erfolgreich.
- Standalone, ILI9341 und ST7789 in PlatformIO sowie Arduino-CLI-Standalone kompiliert. 63 Python-Tests, C++-, JavaScript- und QR-Rastertests erfolgreich.
- Erneute QR-Anmeldung auf dem neuen Stand erfolgreich. Die gespeicherte Anmeldung wurde entschlüsselt und mit den eingegangenen Werten verglichen. Darauf folgte ein erfolgreicher Direktabruf (`docs/account-device-test.json`).
- Nach Hardware-Reset über die USB-Steuerleitung wurden WLAN und Uhrzeit synchronisiert, die gespeicherte Sitzung ohne Browser erneuert und nach rund 26 Sekunden echte numerische Limits gemeldet (`docs/restored-device-test.json`). Die Statusabfrage las keine Zugangsdaten oder konkreten Kontowerte aus.
- Hosttest des Sitzungsspeichers mit mbedTLS 2.28.10 und simulierter NVS bestanden. Die Einstellungsnavigation einschließlich Bestätigen, Zurück, Abmelden und Verbinden wurde mit simulierten Aktionen geprüft. Kein Wechsel auf ein zweites echtes Konto im Rahmen des Tests.
- Der automatische Folgeabruf nach dem Neustart lieferte HTTP 200 und erhöhte den Zähler von 1 auf 2. Die USB-Diagnose wurde danach beendet. Keine Listener auf den üblichen Ports für Bridge, Helfer und Login-Callback.

### Vier Seiten und fünf Designs auf dem DJ-28

- Limits, Fokus, Uhr mit Datum und Übersicht stehen in Mint, Retro, Signal, Papier und Orbit zur Verfügung. Horizontal wechselt die Seite, vertikal das Design. Die Einstellungen bieten zusätzlich „Fuer alle“. Die letzte Seite wird bei Wiederherstellung der Anmeldung beibehalten.
- Die Retro-Skala beginnt bei niedrigen Reserven mit Rot. Über Orange und Gelb geht sie rechts in Grün über. Signal verwendet `#FA4D0F` als Vorlage für den RGB565-Akzent. Der 16-Bit-Puffer belegt 25.600 Byte für 40 Zeilen.
- ILI9341-Standalone aufgespielt und vom Bootloader verifiziert. Die Hardware verglich 40 Testszenen in 120-Zeilen- und 40-Zeilen-Bändern. Alle 9.600 Zeilen stimmten überein. WLAN, Zeitsynchronisation, gespeicherte Anmeldung und direkter Abruf numerischer Limits waren nach dem Update erfolgreich.
- PlatformIO für beide regulären Profile und Standalone sowie Arduino CLI für Standalone kompiliert. Die Hosttests prüfen auch Seitenumlauf, getrennte Designwahl, Bereichsziele, Zeitanzeige und Bildschirmgrenzen. Die [Vorschau](display-preview.png) nutzt synthetische Daten und die Schriften der TFT-Bibliothek. Rundungen und Linien können auf dem Display leicht abweichen.
- Die Ansichten wurden am angeschlossenen DJ-28 vom Nutzer bestätigt.

### Direktabruf alle 30 Sekunden

- Die neue Standalone-Firmware plant den nächsten Aufruf ab Start der Usage-Anfrage. Bei langen Aufrufen bleiben mindestens fünf Sekunden Pause. Fehler vergrößern die Wartezeit, numerische Retry-After-Vorgaben haben Vorrang. Die Zeitsteuerung der optionalen Bridge bleibt unverändert.
- Drei erfolgreiche Abrufe mit numerischen Limitwerten auf dem DJ-28. Nach automatischer Wiederanmeldung starteten sie bei 16.908, 46.947 und 76.983 ms Laufzeit. Die Abstände betrugen 30,039 und 30,036 Sekunden. HTTP 200 bei allen drei Abrufen. Keine Kontowertvergleiche und keine Aussage über die Aktualisierungshäufigkeit des Dienstes selbst.
- Alle drei PlatformIO-Profile, Arduino CLI Standalone und Hosttests bestanden. Zeitsteuerung mit langsamen Antworten, millis-Überlauf und Fehlerpausen geprüft. Messwerte in `docs/verification.json`.

### Reset-Zeiten auf der Limits-Seite

- Mint, Retro, Signal, Papier und Orbit zeigen pro Limit die Restzeit und den lokalen Termin mit Wochentag, Datum und Uhrzeit. Retro hat kleinere Schaltflächen mit angepasstem Touchbereich. Die 320 × 240 Pixel der simulierten Retro-Ansicht entsprechen bei identischen Beispieldaten der freigegebenen Vorlage.
- Beim ersten Live-Test kamen die Prozentwerte an, aber beide Reset-Termine fehlten. Die Übergabe als `JsonVariant` verhinderte das Anlegen neuer Zeitfelder. Der Direktabruf schreibt jetzt über den ArduinoJson-Feldzugriff. Das korrigiert auch die Ablaufzeiten des Reset-Guthabens.
- Die Hosttests prüfen die Zeitfelder vor und nach der Serialisierung, fehlende Termine, Restzeiten unter einer Minute, vergangene Termine, die Zeitumstellung und alle vier Zeitangaben in jedem Design.
- Nach dem erneuten Flashen hat der DJ-28 die gespeicherte Anmeldung wiederhergestellt. Beide Reset-Zeiten ließen sich aus den Live-Daten formatieren. Drei direkte Abrufe lieferten HTTP 200 mit Startabständen von 30,004 und 30,040 Sekunden. Die 40 Testszenen auf dem Gerät zeigten keine Zeilenabweichungen. Eine Sichtprüfung der neuen Texte am physischen Display steht aus.
- 63 Python-Tests, C++- und JavaScript-Tests, drei PlatformIO-Profile und Arduino CLI Standalone bestanden. [Messwerte](verification.json) und [Vorschau](display-preview.png).

### WLAN wechseln ohne erneute Anmeldung

- **WLAN wechseln** startet das geschützte Setup-WLAN auch bei bestehender Verbindung. Der DJ-28 versucht beim Start zuerst das zuletzt eingerichtete Netz, nach 16 Sekunden das zweite und öffnet nach 32 Sekunden ohne Verbindung einmalig das Setup-WLAN. Es schließt nach zehn Minuten, bei erfolgreicher Verbindung oder über „Zurueck“. Die manuelle Aktualisierung steht jetzt unten rechts in den Einstellungen.
- Das Standardformular überträgt ausschließlich WLAN-Name, Passwort und die Auswahl für den reinen WLAN-Wechsel. Die Firmware prüft zuerst die Verbindung mit dem gewählten Netz und speichert danach beide Profile in einem NVS-Eintrag. Bisherige WLAN-Einträge bleiben bis zum ersten erfolgreichen Wechsel lesbar. Die gespeicherte Anmeldung, Kontobezeichnung und Datenquelle werden beim WLAN-Wechsel nicht geändert.
- Hardwareprobe auf dem DJ-28 mit einer temporären Testfirmware. Ein unerreichbarer Netzname im RAM simulierte den Start unterwegs. Das Setup-WLAN startete automatisch. Ein erfolgloser Verbindungsversuch ließ die gespeicherte Sitzung erhalten. Nach dem erneuten Versuch mit dem bekannten WLAN schloss sich der Zugangspunkt. Die Firmware schrieb und prüfte den Profileintrag in einem separaten Testbereich und entfernte ihn wieder. NTP, automatische Anmeldung und ein direkter Limitabruf mit HTTP 200 waren erfolgreich.
- Hosttests decken Profilwechsel, Passwortänderung, Zeitüberschreitung, Überlauf der Zeitbasis, Anzeige des QR-Codes bei bestehender Verbindung und Formularinhalt ab. Ein Durchlauf des Bridge-Tests mit 150-ms-Zeitlimit lief beim parallelen Build in einen Timeout. Die vollständige Wiederholung war erfolgreich. Der Wechsel zwischen zwei realen Routern mit einem Handy bleibt offen.
- Reguläre Standalone-Firmware aufgespielt und verifiziert. Nach dem Neustart waren bestehendes WLAN und Anmeldung ohne Eingabe wieder aktiv. Drei direkte Abrufe lieferten HTTP 200 mit Abständen von 30,007 und 30,032 Sekunden. Alle 40 Render-Szenen ohne Zeilenabweichungen. Beide regulären PlatformIO-Profile, Standalone und der Arduino-CLI-Export kompilierten erfolgreich. [Messwerte](verification.json)

### Feste WLAN-Profile und Einrichtung im Browser

- **Web-Setup** zeigt **Primär / Privat** und **Sekundär / Arbeit**. Die bisherige primäre Verbindung bleibt Privat. Über **Arbeitsnetz speichern** wird der zweite Eintrag geschrieben und zurückgelesen. Das Privatnetz bleibt verbunden. Ob die Zugangsdaten funktionieren, lässt sich erst im Arbeitsnetz prüfen. Ein erneutes Speichern des privaten WLANs verschiebt die Profile nicht mehr.
- Beim früheren Setup waren parallel Stationsbetrieb und Wiederverbindungsversuche aktiv. Der Start des Zugangspunkts wurde nicht geprüft. Die Firmware verwendet während des Handy-Beitritts ausschließlich den Zugangspunkt auf Kanal 6. Vor dem QR-Code prüft sie WLAN-Name, IP und DHCP-Dienst. „Verbunden“ erscheint nach IP-Vergabe. Die technische Diagnose erfasst Beitritt, IP-Vergabe und Trennung ohne Gerätekennungen.
- Auf dem DJ-28 bestätigte eine temporäre Testfirmware das Schreiben und Lesen des Arbeitsprofils in einem separaten Speicherbereich bei aktiver privater Verbindung. Nach 38 Sekunden lief der Zugangspunkt weiter auf Kanal 6 mit ausgeschaltetem Stationsmodus. Nach dem Schließen waren das private WLAN, die gespeicherte Anmeldung und Live-Limits wieder aktiv.
- Die reguläre Firmware wurde aufgespielt und verifiziert. Die ausgelieferte Seite entsprach über HTTPS dem eingebetteten HTML. Ein Konfigurationsversuch ohne PIN-Sitzung wurde mit HTTP 403 abgewiesen. Automatische Anmeldung und direkter Abruf beider Limits mit HTTP 200 bestätigt. Alle drei PlatformIO-Profile, Arduino CLI, 63 Python-Tests sowie C++- und JavaScript-Tests bestanden. Die Verbindung mit einem echten Arbeitsnetz bleibt offen.
- Die ursprüngliche Fehlermeldung am Handy lässt sich aus den alten Stationsmeldungen nicht eindeutig erklären. Ein erneuter Beitritt mit dem betroffenen Handy ist noch nicht bestätigt.
