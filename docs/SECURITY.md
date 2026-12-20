# Aktuelle Ergänzung: Standalone

Die ausdrücklich gewünschte Architekturänderung ist in [ARCHITECTURE-UPDATE.md](ARCHITECTURE-UPDATE.md) dokumentiert. Im neuen Direktmodus liegen **frisch auf diesem Gerät angeforderte OAuth-Zugangsdaten ausschließlich im RAM des ESP32**. Die früheren Aussagen „keine OAuth-Tokens auf dem ESP32“ und „Login nur über Admin-CLI“ beschreiben weiterhin den Bridge-Modus. Für Standalone gilt der vom Nutzer gewählte native Web-/Device-Code-Ablauf mit physischer PIN, HTTPS und Ablaufzeiten. Interne Usage-Routen sind keine zugesicherte öffentliche API. Keine bestehenden Desktop-Sessions werden übernommen und keine OAuth-Tokens in NVS gespeichert. Die folgende Dokumentation des bisherigen Bridge-Modus bleibt ergänzend erhalten.

# DeskJockey – Betrieb und Datenschutz

## Grenzen

Die Firmware enthält ausschließlich ein individuelles Geräte-Secret und die konfigurierte CA, keine ChatGPT-OAuth-Tokens. API und UI können keine Resets einlösen, Credits kaufen, Threads oder Modellanfragen erzeugen. Das RPC-Allowlisting ist restriktiv. Provider-Rohdaten, stderr und Exceptions werden nicht geloggt. HTTP-Access-Logs sind im Startbefehl deaktiviert. /healthz enthält nur Liveness.

Der MVP hält Kontoanzeigen nur im RAM. Bei temporären Fehlern bleiben letzte Messwerte mit unverändertem fetched_at und Offline-/Stale-Markierung erhalten. Abmeldung/Anmeldewechsel invalidiert den Cache über eine lokale Revisionsdatei und sperrt Abfragen während des Adminvorgangs. Die Firmware sieht die Löschung bei der nächsten erfolgreichen Bridge-Abfrage (normal 30 s). Ein ausgeschaltetes/offline Gerät kann keinen Logout-Push empfangen; es zeigt ausschließlich gekennzeichnete alte Daten bis zur Wiederverbindung. Keine Historie wird persistiert.

## Auth und Rotation

- Auth ausschließlich in dediziertem DJ_CODEX_HOME (Standard `~/.deskjockey-auth/work`), Mode 0700, Dateispeicher explizit konfiguriert. Niemals existierendes `~/.codex` oder Arbeits-/IDE-Tokens kopieren/mounten. Der Adapter verweigert dieses Default-Verzeichnis und entfernt geerbte OPENAI_/CODEX_-Variablen vor Prozessstart.
- Admin-CLI nur lokal, Login im interaktiven Terminal. Gerätecode nur transient anzeigen, nicht umleiten, fotografieren oder speichern. Bei Timeout Login abbrechen; Terminalansicht leeren. Terminal-Scrollback kann dennoch Text enthalten und ist lokal zu behandeln.
- Nach einem harten Abbruch der Admin-CLI kann `deskjockey-auth-busy` stehen bleiben: Bridge zeigt absichtlich keine Werte. Adminprozess beenden, `deskjockey-admin status` prüfen, nur diese Sperrdatei entfernen und Revisionsdatei berühren; keine Auth-Dateien manuell bearbeiten.
- Secret pro Gerät: 32 zufällige Bytes (als Hex 64 Zeichen). DJ_TOKEN_FILE erlaubt mehrere Zeilen. Widerruf: betreffende Zeile entfernen und Bridge neu starten. Rotation mit kurzer Überlappung: neues Secret ergänzen, Firmware/NVS neu provisionieren, altes Secret entfernen, Bridge neu starten.
- secrets/-Verzeichnis Mode 0700; lokal Token Mode 0600. Docker-Compose-Dateisecrets behalten auf manchen Hosts Quellrechte: falls UID 10001 nicht lesen kann, explizite ACL für diesen Containerbenutzer einrichten oder Token-Datei innerhalb des ausschließlich benutzereigenen 0700-Verzeichnisses auf 0444 setzen. Nicht das Auth-Verzeichnis öffnen. Keine Secrets im Build-Kontext.
- NVS und Firmware sind im MVP nicht verschlüsselt: physischer Zugriff kann WLAN-/Geräte-Secret offenlegen. Kein Secure-Boot/eFuse-Setup erfolgt.

## Transport

Live-Daten nur über HTTPS mit Hostname und CA-Prüfung. Kein setInsecure, keine automatischen Redirects; unbekannte Zeit verhindert TLS-Abruf. HTTP ist ausschließlich mit explizitem DJ_MOCK_HTTP=1 für synthetische Daten zulässig; der Client lehnt live-Responses auf diesem Pfad ab. Konfiguration per ignoriertem Header, danach NVS; kein offener SoftAP und keine öffentliche Admin-API.

Bridge nur auf Loopback binden; TLS-Reverse-Proxy im freigegebenen Netz. Keine Router-Portfreigabe. Proxy muss Authorization weiterreichen und Zugang/Rate-Limit begrenzen. Nicht aus dem Internet exponieren. Auth- und Geräte-Volumes getrennt von Quellcode, Logs und Image halten. Backups der Auth enthalten sensible Zugangsdaten.

Schema-Quelle: [offizieller App Server](https://learn.chatgpt.com/docs/app-server), gepinnte Version 0.179.0 und generierte Dateien unter contracts/upstream. Backend-Fehlercodes sind nicht vollständig semantisch spezifiziert; unbekannte Fehler werden konservativ als Fehler/offline angezeigt. Live-Account-Abgleich ist noch offen.

## Kurz laufender Browser-Einrichtungshelfer

Der neue Helfer bindet nur an 127.0.0.1, prüft Host/Origin/CSRF und überträgt frische Tokens aus einem privaten temporären CLI-Profil ausschließlich per verifiziertem Geräte-HTTPS. Browser und Prozessargumente erhalten keine Tokens. Import benötigt bestehende physische PIN-Freigabe; es gibt keinen anonymen Import. Nach bestätigter Übergabe werden Profil und App Server entfernt/beendet, ohne die Geräteanmeldung global zu widerrufen. Native Provider-TLS verwendet vollständige öffentliche GTS-/ISRG-Rootzertifikate mit der Standard-Kettenprüfung; kein unsicherer TLS-Modus. Details: BROWSER-SETUP-HELPER.md.

## QR-Einrichtung im Standalone-Profil

Der erste QR-Code enthält nur die temporären WLAN-Zugangsdaten des Geräts. Nach erfolgreicher Verbindung schaltet die Firmware diesen Zugangspunkt ab. Die Adresse der lokalen HTTPS-Oberfläche und die OpenAI-Anmeldeadresse werden ohne PIN, Gerätecode oder Tokens kodiert. Der Einmalcode ist im Assistenten sichtbar. Das Display während der Einrichtung vor fremden Blicken schützen. Die technische Diagnose gibt weder den QR-Inhalt noch den Gerätecode aus.

## Gespeicherte Anmeldung im Direktmodus

Der ESP32 speichert nur die Kontozuordnung und das Refresh-Token als verschlüsselten NVS-Datensatz. AES-256-GCM verwendet pro Schreibvorgang eine zufällige 96-Bit-Nonce und einen 128-Bit-Tag. Die Gerätekennung ist in die Authentifizierung eingebunden. Für unterschiedliche Geräte jeweils eigene Build-Geheimnisse verwenden. Die Datei `secrets/deskjockey-session.key` wird von `scripts/prepare_device_tls.py` einmalig erzeugt und bei weiteren Builds wiederverwendet. Sie muss wie die lokale Geräteidentität und alle Firmwareartefakte privat bleiben. Schlüsselverlust oder Schlüsselwechsel erfordert eine neue Anmeldung.

Die Verschlüsselung schützt einen einzeln ausgelesenen NVS-Datensatz. Der Schlüssel ist auch in der Firmware enthalten. Wer Zugriff auf den vollständigen unverschlüsselten Flash oder ein privates Build-Artefakt und den Datensatz hat, kann die Anmeldung auslesen. Hardware-Flash-Verschlüsselung, Secure Boot und eFuses bleiben unverändert. Gerätezugriff entsprechend beschränken. Abmelden löscht den aktiven NVS-Eintrag, garantiert keine physische Überschreibung alter Flash-Seiten und widerruft keine externen Sitzungen.
