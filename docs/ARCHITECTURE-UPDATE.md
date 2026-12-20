# DeskJockey – eigenständige Kontodaten und Webeinrichtung

## Verbindliche Änderung durch den Nutzer

Der Nutzer verlangt ausdrücklich aktuelle Codex-Werte ohne laufende Bridge und die Einrichtung/Anmeldung auf `deskjockey.local`. Das ersetzt die frühere Festlegung in Abschnitt 2 des ursprünglichen Auftrags, die einen App-Server/Bridge für Live-Werte voraussetzte und direkte ChatGPT-Endpunkte sowie OAuth-Tokens auf dem ESP32 ausschloss. Die Originaldatei bleibt unverändert als Verlauf erhalten.

## Neue Betriebsarten

- **Standalone direkt (experimentell):** ESP32 verbindet sich selbst per geprüftem HTTPS mit dem Codex-Backend. Es übernimmt den Device-Code-Ablauf aus dem offiziellen Quellstand `rust-v0.179.0`, Tag-Commit `d87013953bd3d917a546894a1c92ad5926d7f200`. Die eigentliche Anmeldung erfolgt auf `https://auth.openai.com/codex/device`, nicht in einem DeskJockey-Passwortformular. Die internen Usage-Routen sind keine zugesicherte öffentliche API. Änderungen oder Dienstrestriktionen können Anpassungen erfordern; keine Garantie aus der Existenz des Open-Source-Clients ableiten.
- **Bridge (optional):** vorhandener Python-App-Server-Adapter bleibt als alternative Datenquelle. Kein laufender Bridge-Prozess ist Voraussetzung für den Direktmodus.
- **Offline:** Fokus, Navigation, Themes und Helligkeit bleiben lokal. Ohne Internet gibt es keine aktuellen Kontomessungen; letzte RAM-Werte werden als alt/offline gekennzeichnet. Nach Neustart ohne Anmeldung leere Werte, keine Mock-Fallbacks.

## Anmeldung und Datenspeicherung

Das Gerät speichert die Kontozuordnung und das Refresh-Token als gemeinsamen AES-256-GCM-Datensatz in NVS. Das Access-Token bleibt im RAM. Beim Start mit gültiger Uhrzeit und WLAN erneuert der Worker die Sitzung, prüft die Kontozuordnung und schreibt ein rotiertes Refresh-Token zurück. Jeder Schreibvorgang wird durch Entschlüsseln und Vergleichen kontrolliert. Es werden keine bestehenden Desktop-/CLI-Sitzungen importiert. Sicherheitsgrenzen und Schlüsselverwaltung stehen in SECURITY.md.

Nur Auth-POSTs für Gerätecode/Token/Refresh und GETs für Usage/Resetdetails sind im Direktprovider freigegeben. Keine Modell-/Thread-/Einlöse-/Kaufoperationen. Interne Account- und Reset-IDs werden nicht ans Display oder ins Statusprotokoll gegeben. Tokenantworten und Gerätecodes werden nicht geloggt. Der kurzlebige Gerätecode erscheint am Display im Einrichtungsassistenten und in der freigegebenen HTTPS-Websitzung. Der OpenAI-QR-Code enthält ausschließlich die feste Anmelde-URL. Der separate WLAN-QR-Code enthält die zufälligen Zugangsdaten des temporären Access Points.

## Lokale Webeinrichtung

- Eigene lokale HTTPS-Identität für `deskjockey.local` und die initiale Setup-IP `192.168.4.1`; private Schlüssel bleiben ignoriert in lokalen Dateien/Firmware-Artefakten. Keine automatische Änderung des Rechner-Vertrauensspeichers.
- Browser muss die lokale Geräteidentität einmal bewusst bestätigen; Zertifikat-Fingerabdruck wird am Gerät angezeigt. Danach nur HTTPS, kein Abschalten von TLS-Prüfung beim Backend.
- Ohne gespeichertes WLAN: zeitlich begrenztes WPA2-Setup-WLAN mit zufälligem Passwort. SSID, Passwort und PIN nur am Display. Anmeldung an der Webeinrichtung erfordert die aktuelle Geräte-PIN, ist rate-limited und nur während des physischen Einrichtungsfensters möglich.
- Secure/HttpOnly/SameSite-Strict-Cookie, eigener CSRF-Header, Origin- und Host-Prüfung. Keine freigiebige CORS-Regel; keine Roh-Tokens oder WLAN-Passwörter in Antworten. Gerätecode und Kontodaten werden nur in der freigegebenen TLS-Sitzung angezeigt.
- Der Webserver und ausgehende Netzwerkoperationen laufen abseits des TFT-/Touch-Loops. Ein TLS-Serversocket begrenzt RAM-Bedarf. Der bestehende Bildpuffer bleibt erhalten.

## Referenzen

[Device-Code-Implementierung 0.179.0](https://github.com/openai/codex/blob/rust-v0.179.0/codex-rs/login/src/device_code_auth.rs), [OAuth-Client](https://github.com/openai/codex/blob/rust-v0.179.0/codex-rs/login/src/oauth/client.rs), [Usage-/Reset-Leser](https://github.com/openai/codex/blob/rust-v0.179.0/codex-rs/backend-client/src/client/rate_limit_resets.rs), [Resetdetail-Auswertung](https://github.com/openai/codex/blob/rust-v0.179.0/codex-rs/app-server/src/request_processors/account_processor/rate_limit_resets.rs). Das Firmware-Mapping berücksichtigt den autoritativen Count einer erfolgreichen Detailantwort; bei fehlgeschlagenem Detailabruf bleibt der Count aus Usage erhalten, wie im gepinnten App-Server.

## Kurz laufender Browser-Einrichtungshelfer

Auf ausdrücklichen Nutzerwunsch ergänzt: Der Browser-OAuth-Callback läuft vorübergehend auf dem Rechner im offiziellen, gepinnten Codex App Server, mit einem neuen privaten Anmeldeprofil. Ein Loopback-Helfer übergibt die frisch erhaltenen Zugangsdaten über die PIN-freigegebene HTTPS-Sitzung an das Gerät und beendet danach App Server und Helfer. Native Firmware bleibt alleiniger Laufzeit-Provider; sie aktualisiert und erneuert Tokens selbst. Die bisherige Entscheidung „keine laufende Bridge erforderlich“ bleibt erhalten. Details und Abnahmegrenzen: BROWSER-SETUP-HELPER.md.
