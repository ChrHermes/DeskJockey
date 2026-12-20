# DeskJockey · Browser-Anmeldung mit Einrichtungshelfer

Der Helfer gehört zu `deskjockey-bridge`, läuft aber ausschließlich während der Anmeldung. Nach bestätigter Übergabe lädt und erneuert `deskjockey-firmware` die Kontodaten selbst. Keine laufende Bridge, kein laufender PC und kein NAS sind für den Direktbetrieb erforderlich. WLAN/Internet bleiben erforderlich. Der direkte Usage-Provider ist weiterhin experimentell.

## Einrichtung auf dem Rechner

1. DeskJockey einschalten und mit dem eingerichteten WLAN verbinden lassen. Auf dem Display **Einstellungen → Web-Setup** öffnen, damit eine aktuelle PIN freigegeben ist.
2. Auf dem Rechner `scripts/DeskJockey-einrichten.command` starten. Alternativ im Repository:

   ```sh
   scripts/DeskJockey-einrichten.command
   ```

3. Der Browser öffnet **http://127.0.0.1:8765/**. Dort die aktuelle Display-PIN eingeben und **Browser-Anmeldung vorbereiten** wählen. Die bisherige Geräteanmeldung wird ersetzt; WLAN und Kalibrierung bleiben erhalten.
4. **Mit ChatGPT anmelden** öffnet die offizielle OpenAI-Seite. Dort Konto und gegebenenfalls Workspace wählen sowie Anmeldung/MFA abschließen. Es ist kein Gerätecode abzutippen. Der registrierte Loopback-Rücksprung wird durch den offiziellen Codex-Client verarbeitet.
5. Zur Helferseite zurückkehren: Nach sicherer HTTPS-Übergabe und Empfangsbestätigung zeigt sie den Abschluss. Der Helfer beendet sich nach wenigen Sekunden automatisch, inklusive seines Codex-Unterprozesses. Danach kann der Rechner ausgeschaltet werden. Die Geräteoberfläche und die Anzeige am DJ-28 zeigen den Stand des eigenständigen Datenabrufs.

Der Link unter **Codex-Konto → Einrichtungshelfer öffnen** auf `https://deskjockey.local` führt ebenfalls zur laufenden Helferseite. Er muss auf demselben Rechner geöffnet werden, auf dem der Helfer läuft; `127.0.0.1` auf einem Handy bezeichnet das Handy. Der Helfer startet kein dauerhaftes Hintergrundprogramm und endet spätestens nach 15 Minuten. Bei Abbruch `Ctrl+C` im Helferterminal verwenden; bei Bedarf neu starten.

## Voraussetzungen und Grenzen

- Das Repository benötigt seine vorbereitete `.venv` und den gepinnten Codex-Client unter `tools/node_modules/.bin/codex` (0.179.0). Keine Änderung einer bestehenden Codex-Installation oder ihrer Anmeldung.
- Das öffentliche Gerätezertifikat liegt unter `secrets/deskjockey-device-cert.pem`. Der Helfer verwendet es für Zertifikats- und Hostnamenprüfung. Es gibt keinen unsicheren TLS-Modus und keine automatische Übernahme eines beliebigen Netzwerkzertifikats. Private Geräteschlüssel und Firmwareartefakte nicht weitergeben.
- Der ESP32 speichert die Anmeldung verschlüsselt. Den Speicherstatus in den Einstellungen prüfen.
- „Übergabe bestätigt“ bedeutet, dass das Gerät die neue Anmeldung angenommen und Direktmodus gewählt hat. Der tatsächliche Usage-Abruf und der Vergleich der Kontowerte sind gesonderte Abnahmeschritte. Nicht verfügbare Werte werden nicht durch Mock-Daten ersetzt.

## Ablauf und Schutz

Der Helfer bindet seine Oberfläche ausschließlich an IPv4-Loopback. Host-, Origin-, Cookie- und CSRF-Prüfungen schützen die Startaktion; es gibt keine CORS-Freigabe. Die Display-PIN wird nur zur Gerätefreigabe verwendet. OpenAI-Passwörter und MFA werden ausschließlich auf der offiziellen Seite eingegeben.

Für jeden Versuch entsteht ein neues privates temporäres `CODEX_HOME` (0700). Der gepinnte App Server startet `account/login/start` mit `type=chatgpt`; PKCE, State und Callback verarbeitet der offizielle Client. Bestehende Auth-Caches und OS-Schlüsselbunde werden nicht importiert. Aus dem frisch erstellten Profil werden ausschließlich die benötigten Tokens übernommen. Sie gelangen direkt vom Helfer über verifiziertes HTTPS an das freigegebene Gerät, nie in den Browser, die Kommandozeilenargumente oder Zugriffslogs.

Die Firmware akzeptiert `/api/helper-login` nur mit gültiger Geräte-Websitzung, CSRF und passendem Origin/Host. Sie begrenzt die Übergabe auf 32 KiB, validiert die benötigten Felder und Accountmetadaten und bestätigt eine einmalige Übergabe-ID. Der Helfer wiederholt bei einer verlorenen Antwort nicht blind die Tokenübergabe, sondern fragt diese Empfangsbestätigung ab. Direktmodus, verschlüsselte Kontozuordnung und Refresh-Token bleiben gespeichert. Abmelden kann eine ausstehende Übergabe abbrechen.

Danach wird der App Server beendet und das temporäre Profil entfernt. Ein globales OpenAI-Logout findet nicht statt, da dies die gerade ans Gerät übergebenen Zugangsdaten widerrufen könnte. Python-Speicher wird nicht als garantiert überschrieben ausgegeben; es werden keine dauerhaften Kopien angelegt. Bei Fehlern bleiben Helferoberfläche und ein begrenztes Wiederholungsfenster verfügbar, temporäre Anmeldeprofile werden auch dann entfernt.

## Tests

- Automatisierte Tests prüfen frisches Profil, erfolgreiche Übergabe, Bereinigung bei Fehlern, nicht ausgegebene Tokens, fehlende Wiederholung bei verlorener Übergabeantwort, feste OpenAI-Zieladresse, Loopback-Host/Origin/CSRF und verifiziertes HTTPS ohne Geheimnisse in Prozessargumenten.
- Ein Smoke-Test mit dem echten Codex 0.179.0 hat Auth-Link, Loopback-Callback, PKCE/State und Bereinigung nach Abbruch geprüft, ohne ein persönliches Konto anzumelden.
- Die vollständige persönliche Anmeldung, tatsächliche Übergabe und native Kontowerte nach beendetem Helfer werden erst nach Nutzerfreigabe als bestanden dokumentiert. Aktueller Stand in `STATUS.md`.
