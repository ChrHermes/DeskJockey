# DeskJockey – Einrichtung und Betrieb

## Lokales Mock-Netz

Die schnellste Firmwareabnahme ist die Offline-Mock-Firmware. Für Netzwerkfehler-/Reconnect-Tests Bridge wie in README starten; nur für synthetische Daten auf der **konkreten privaten LAN-Adresse** statt 127.0.0.1 binden, z. B. uvicorn `--host <LAN-IP>`. Netzwerk-/Firewall-Freigaben werden durch die Implementierung nicht geändert. ESP32 braucht 2.4-GHz-WLAN und Zugang zum Bridge-Host. DJ_URL ist die Basis ohne abschließenden Slash. DJ_TOKEN muss exakt einer Zeile der DJ_TOKEN_FILE entsprechen. Alle Dateien lokal ausfüllen; keine Secrets hier einsenden.

`config.local.h` initialisiert WLAN, URL, Secret und CA in NVS, schreibt nur geänderte Werte und wird ignoriert. Für Änderungen Header lokal anpassen und neu flashen. Firmware ohne Header kann bestehende NVS-Konfiguration weiterverwenden. Den Header entfernen löscht NVS nicht. Für ein absichtliches Zurücksetzen keine Full-Chip-Erase-Anleitung verwenden; gezielte sichere Löschfunktion ist spätere Erweiterung. Kalibrierung unter Status/Setup erneut starten. mDNS-Name ist deskjockey.local; DJ_URL ist der getrennte Name der Bridge, nicht der Displayhostname. Das Gerät bietet keinen Webserver an.

## HTTPS

1. Einen erlaubten Hostnamen und Reverse Proxy bereitstellen (z. B. Synology Reverse Proxy oder bestehender interner Proxy). SAN des Zertifikats muss dem Hostnamen in DJ_URL entsprechen. Zertifikatskette muss vollständig sein.
2. Bridge-Upstream nur im internen Container-/Loopback-Netz, Port 8742. Authorization-Header weiterreichen. TLS außen auf 443, aktuelle zulässige TLS-Einstellungen gemäß Hostrichtlinie.
3. Root-/interne CA als PEM in DJ_CA hinterlegen. Niemals setInsecure aktivieren. Zugriff auf NTP ermöglichen; ohne verlässliche Uhr startet der Live-Abruf nicht. Fokus und Navigation funktionieren weiter.
4. Falsche CA/Hostname/abgelaufenes Zertifikat müssen zu Bridge offline führen, ohne UI-Blockade. CA-Wechsel über erneutes lokales Provisioning; Secret dabei getrennt rotieren.

Die Bereitstellung echter Zertifikate und produktiver Netzfreigaben ist eine eigene Nutzer-/Administrationsaufgabe. Es wurden keine Netzwerkregeln oder externen Dienste eingerichtet.

## Bridge-Betrieb

Python 3.12 und projektlokale Codex-CLI 0.179.0; npm-Lockfile und Python-Lockfiles sind Teil des Repositories. `DJ_PROVIDER` ist strikt mock/live. `DJ_ACCOUNT_LABEL` ist ein lokales unverwechselbares Label (max. 32 Zeichen). Ein einziges Profil im MVP. Kein OAuth-Token, E-Mail oder Account-ID aus dem Dienst im Snapshot.

| Variable | Verwendung |
|---|---|
| DJ_PROVIDER | mock (Default) oder live |
| DJ_TOKEN_FILE | Datei mit individuellen Geräte-Secrets, eine Zeile pro Gerät |
| DJ_CODEX_BIN | Pfad zur gepinnten CLI |
| DJ_CODEX_HOME | dedizierter geschützter Auth-Speicher |
| DJ_ACCOUNT_LABEL | lokales Profil-Label |
| DJ_BIND / DJ_PORT | Compose-Hostbindung, Default 127.0.0.1:8742 |

Provider-Cache im RAM, Defaultabruf 120 s, Stale ab >300 s. Refresh maximal alle 10 s; Providerabfragen seriell und Notifications koalesziert. Bei Fehlern exponentieller Backoff bis 900 s plus Jitter und optional Retry-After; Geräte-Refresh umgeht diesen Backoff nicht. `fetched_at` bleibt Zeitpunkt des letzten erfolgreichen vollständigen Abrufs. Authfehler löschen Werte, temporäre Fehler behalten gekennzeichnete alte Daten. Resetablauf stößt neuen Abruf an, ändert niemals selbst Count/Quote.

## Synology DS920+ / Always-on-Host

1. Container Manager/Compose auf freigegebenem Host verwenden. DS920+ ist x86_64; das Dockerfile unterstützt die jeweilige Zielarchitektur über Node-/Python-Basisimages und npm-Plattformpaket. Lokal getestete Architektur siehe STATUS.md. Quellcode ohne secrets/ in einen eigenen Projektordner übertragen. Kein Codex-Entwicklungsverzeichnis mounten.
2. Image auf Zielhost mit `docker compose build` bauen. Container läuft als **UID/GID 10001**, ohne zusätzliche Capabilities, mit read-only Root und /tmp tmpfs. Nicht privilegiert starten.
3. Benanntes Volume deskjockey-auth speichert `/auth/work`. Es wird initial mit Containerbesitz angelegt; bei manuell angelegtem Bind-Mount Besitzer 10001:10001 und Mode 0700 setzen. Auth-Dateien nur für diesen Benutzer. Auf DSM ACLs zusätzlich prüfen; keine pauschalen 0777-Rechte. Backups geschützt behandeln.
4. Gerätesekret als getrenntes Compose-Dateisecret. Lesbarkeit für UID10001 gezielt prüfen: `docker compose exec deskjockey-bridge python -c "import os; print(os.access('/run/secrets/device-token', os.R_OK))"` (druckt keinen Wert). Siehe SECURITY.md für ACL-/Dateimodusoptionen.
5. Interaktiver Login nur mit `docker compose exec deskjockey-bridge deskjockey-admin login`. Auf offiziellem Dienst mit eigenem Konto anmelden, Geschäftskonto bewusst wählen. Kein Login im Dockerfile/Image. Auth überlebt Containerneustart; Volume niemals mit `down -v` löschen.
6. DJ_PROVIDER=live aktivieren und Proxy/TLS einrichten. DSM-Reverse-Proxy zu Loopback:8742; separater Proxycontainer im erlaubten Netz kann intern zum Servicenamen verbinden. Keine öffentliche Portweiterleitung. Healthcheck ist nur Liveness, kein Beweis gültiger Anmeldung.
7. NAS zu Hause bedeutet keine Erreichbarkeit aus dem Büro. Erst genehmigten internen Host, zugelassenen VPN-Zugang oder andere freigegebene Lösung bestimmen. Kein VPN wird installiert und kein Unternehmens-Consent angenommen.

## Abnahme und Störfälle

- Bridge stoppen → Firmware zeigt letzten Stand/Alter + Bridge offline; Touch/Fokus weiter bedienen. Bridge starten → Abruf ohne Firmware-Reboot.
- WLAN aus/an → Reconnect, keine Timerpause. Keine NVS-Schreibschleife pro Poll.
- Geräte-Power-Cycle → Seite, je Theme, Helligkeit, Dauerwahl und Kalibrierung erhalten; Timer Idle. Kein Arbeitsdatencache in NVS.
- Logout → Bridge-Snapshot sofort ohne Kontowerte, Firmware beim nächsten Poll. Wiederanmelden → reguläre Abfrage ohne Firmware-Neustart. Bei offline Gerät bleiben nur klar alte Werte bis Reconnect.
- Quoten, Resetzeiten, Credit-Zustand, Anzahl und Verfälle mit offizieller Codex-Usage-Anzeige vergleichen. Keine echten Resets einlösen. Nicht vorhandene positive Accountfälle ausschließlich mit Fixtures prüfen.
- Zwei Stunden Dauerlauf und Heapverlauf erfassen. Hardwarefotos/Bedienabnahme separat in STATUS.md dokumentieren.
