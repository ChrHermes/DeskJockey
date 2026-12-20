# Codex Desk Display — Implementierungsauftrag

Stand: 18.12.2026 · Zielhardware: LCDWIKI E32R28T, 2,8 Zoll · Projekt: eigenständiges Schreibtisch-Gadget

## 0. Auftrag an Codex

Setze dieses Dokument in einem Git-Repository als lauffähiges Projekt um. Beginne mit der Bestandsaufnahme (Repository, vorhandene Tools, angeschlossene Hardware). Erstelle danach einen kleinen, überprüfbaren vertikalen Durchstich: Display und Touch, Mock-Daten, echter Account-Provider und schließlich Netzwerkbetrieb. Arbeite die Tasks in der vorgegebenen Reihenfolge ab. Nutze bestehende Projektkonventionen, falls ein Repository bereits existiert. Dokumentiere Abweichungen.

- Implementiere die als **MVP** markierten Tasks. Für **V1.1** und **später** nur die nötigen Schnittstellen und einen Backlog anlegen; nicht ungefragt zusätzliche Dienste, Cloud-Ressourcen oder externe Konten einrichten.
- Liefere vollständigen Quellcode, reproduzierbare Builds, Tests, Firmware-Upload-Anleitung, Konfigurationsbeispiele und eine kurze Hardware-Checkliste. Kein reines Architekturkonzept als Endergebnis.
- Nutze lokale Tests und Mock-Daten von Anfang an. Falls das Display nicht am Entwicklungsrechner verfügbar ist, liefere flashbare Firmware und genaue manuelle Testschritte. Behaupte keine bestandenen Hardware- oder Live-Account-Tests ohne tatsächlichen Nachweis.
- Echte Anmeldung, Auswahl des Geschäftskontos sowie Freigaben für Unternehmensnetzwerk oder Microsoft 365 dürfen durch den Nutzer erforderlich sein. Keine Zugangsdaten abfragen oder ins Repository schreiben. Keine Reset-Guthaben einlösen, keine Credits kaufen, keine produktiven Account-Einstellungen ändern.
- Am Ende jeder Phase Build-/Testergebnisse, offene Punkte und Startbefehle in `docs/STATUS.md` aktualisieren.

## 1. Produktidee und Prioritäten

Kompaktes, angewinkeltes Retro-Gehäuse für den Arbeitsplatz mit 2,8-Zoll-Touchscreen. Ein Blick soll genügen, um die Codex-Reserven zu erkennen. Das Gerät ist kein ChatGPT-Chatclient und kein Ersatz für die Codex-Desktop-App.

| Funktion | Priorität | Erwartung |
|---|---|---|
| Codex Limits | MVP | 5-Stunden- und Wochenfenster mit Restprozent, Balken und nächstem regulären Reset |
| Usage Credits | MVP | Ob zusätzliches Nutzungsguthaben verfügbar ist; Betrag wenn vom Dienst geliefert |
| Reset-Guthaben (banked resets / earned rate-limit reset credits) | MVP | Anzahl, nächster bekannter Verfall, Detailansicht aller gelieferten Reset-Guthaben |
| Themes | MVP | Klar lesbare Balkenansicht; zweite Retro-Ansicht mit eigener Büroklammer-Figur |
| Fokus | MVP | Lokal laufender Fokus-Timer mit 25/50 Minuten, Start/Pause/Fortsetzen und Beenden per Touch |
| WLAN, Setup, Fehleranzeige | MVP | Keine native Handy-App erforderlich; Wiederverbindung nach Strom-/WLAN-Ausfall |
| Physischer Fokustaster | V1.1 | Größere flache Taste am Gehäuse, optionaler GPIO-Eingang; noch nicht montiert |
| Zwei Codex-Konten | V1.1 | Geschäftlich/privat, getrennte Anmeldungen, Profile und Daten; MVP ein Konto, konfigurierbares Label |
| Outlook | V1.1 | Nächste drei Termine, optional mit Betreff, unabhängig von laufender PC-App bei erlaubtem Graph-Zugang |
| PC-Addon | später | Codex arbeitet/wartet, optional Rechnerstatus; kein Zwang zur Installation |
| Straßenbahn-Anzeige 4 Zoll | außerhalb | Eigenes Projekt; keine Treiberannahmen vom 4-Zoll-Modell übernehmen |

## 2. Systemarchitektur

Das Display ist im täglichen Betrieb ohne angeschlossenen PC nutzbar. ESP32 rendert und bedient das UI selbst, benötigt für Live-Kontodaten jedoch einen erreichbaren Dienst. Keine inoffiziellen ChatGPT-Webendpunkte direkt aus dem Mikrocontroller aufrufen.

```mermaid
flowchart LR
  ESP["ESP32: Anzeige und Fokus"] <-->|"HTTPS, JSON"| B["Python-Bridge"]
  B <-->|"JSON-RPC, stdio"| C["Codex App Server"]
  C <-->|"ChatGPT-Anmeldung"| O["OpenAI"]
  B -. optional .-> G["Microsoft Graph"]
  P["PC-Addon, später"] -.-> B
```

**Empfohlener Stack (Vorgabe für diese Umsetzung, begründete Änderungen erlaubt):**

- Firmware: C++ / Arduino-ESP32, TFT_eSPI, XPT2046_Touchscreen, ArduinoJson, Preferences/NVS, WiFi, HTTPClient/WiFiClientSecure. PlatformIO mit Arduino-Framework und festgeschriebenen, getesteten Versionen. Arduino-IDE-Anleitung und vollständige lokale Display-Konfiguration bereitstellen; keine Änderungen an global installierten Bibliotheken voraussetzen. Kein umfangreiches LVGL-Setup nötig für dieses UI.
- Bridge: Python 3.12, FastAPI, Pydantic, asyncio-Subprozess, pytest; statischer kleiner Setup-Bereich oder lokale Admin-CLI. Dockerfile und Compose, keine externe Datenbank notwendig. Ein persistent geschütztes Volume für Codex-Auth; getrennt von Entwicklungs-/Arbeits-Codex.
- Entwicklung: zunächst Bridge auf Mac/Windows/Linux im gleichen Testnetz wie das ESP32. Später z. B. Synology DS920+ (Docker/Compose) oder anderer freigegebener Always-on-Host. Auf dem DS920+ muss das Display aus dem jeweiligen Netz erreichbar sein; Heim-NAS ist im Büro nicht automatisch erreichbar. Kein einfaches Portforwarding ins Internet. Für den Arbeitseinsatz erst freigegebene Netz-/Hosting-Lösung festlegen, ggf. internes Hosting oder zugelassener VPN-Zugang.
- Fokus-Timer, Theme-Wechsel und Navigation funktionieren vollständig offline. Kontodaten und Outlook sind nur mit Bridge und Internet aktuell. Keine ChatGPT-OAuth-Tokens auf dem ESP32.

## 3. Informationen zur Hardware und Bring-up

Gekauft und angekommen: RCmall/LCDWIKI E32R28T, ESP32-WROOM-32E, 2,8 Zoll, 320 × 240 im Querformat, resistiver Touch, USB-C (Strom/serielles Flashen). Revision noch an der echten Platine ablesen. Die ursprüngliche E32R28T-Variante nutzt üblicherweise ILI9341(V), E32R28T-1 nutzt ST7789P3. Jeweils Herstellerbeispiel und konkrete Platinenrevision gegenprüfen. Nicht blind ein generisches „Cheap Yellow Display“-Setup verwenden.

| Signal | GPIO laut E32R28T-Herstellerunterlagen |
|---|---:|
| LCD SCK / MOSI / MISO | 14 / 13 / 12 |
| LCD CS / DC | 15 / 2 |
| LCD Reset | EN (gemeinsamer Reset, Software-Pin ggf. -1) |
| LCD Backlight | 21, aktiv HIGH |
| Touch SCK / MOSI / MISO | 25 / 32 / 39 |
| Touch CS / IRQ | 33 / 36 |
| Vorschlag Fokustaster (optional) | 35 |

LCD und Touch benutzen getrennte physische SPI-Pins. LCD auf HSPI, Touch auf eigener SPIClass (z. B. VSPI mit den expliziten Touch-Pins). Touch nicht implizit über die LCD-SPI-Konfiguration lesen. Beim Start unbenutzte Peripherie gemäß Schaltplan in sicheren Zustand setzen (SD-CS, Audio, ggf. LEDs). GPIO12/GPIO15 und andere Boot-Strapping-Pins nicht extern umbeschalten.

Bring-up:

1. Platinenaufdruck, Flashgröße und gegebenenfalls Factory-Demo prüfen. Kein Full-Chip-Erase ohne Rückfrage; keine eFuses ändern. Flash/Partitionen anhand der tatsächlich vorhandenen Hardware festlegen.
2. Herstellerprofile für beide LCD-Revisionen ins Repository, mit dokumentiertem Auswahlparameter. RGB565-Farbtest (R/G/B, Weiß/Schwarz), Checkerboard, Randmarkierungen und Orientierung testen. Display im vorgesehenen Gehäuse als Landscape ausrichten. Bei Weißbild, invertierten Farben oder Spiegelung zunächst Treiber, Inversion, RGB/BGR, SPI und Rotation untersuchen.
3. Touch-Rohkoordinaten und Druckwert ausgeben. Kalibrierung mit vier oder fünf Zielpunkten, Achsen-/Orientierungstransformation, Plausibilitätsprüfung und persistenter Speicherung nach Treiberprofil und Rotation. Kalibrierung jederzeit neu startbar.
4. PWM-Dimmung der Hintergrundbeleuchtung, sofern auf der Revision möglich. Verwendete Version des ESP32-Arduino-Core beachten. Serieller Diagnosemodus ohne Geheimnisse.

**Optionale Taste**: Erst nach Prüfung des realen EXPAND-Pinouts GPIO35 verwenden. GPIO35 ist nur Eingang und besitzt keinen internen Pull-up: externer Pull-up (z. B. 2,2–10 kΩ an 3,3 V), Schließer nach GND, aktiv LOW, Entprellung ca. 30 ms. Feature standardmäßig deaktiviert bis Schalter angeschlossen. Keine BOOT-Taste als Ersatz voraussetzen. Logitech-MX-Mechanical-Schalter und mechanische Konstruktion sind noch nicht final geprüft.

## 4. UI und Bedienung

Eine unabhängige Seiten- und Theme-Verwaltung. Zum Start sind Codex und Fokus aktiv; Outlook erscheint nach Aktivierung der Erweiterung. Setup über kleine Status-/Einstellungsaktion, nicht als dauerhaft störende Hauptseite.

| Eingabe | Aktion |
|---|---|
| Links/rechts swipen | Nächste/vorherige Funktion, zyklisch |
| Hoch/runter swipen | Nächstes/vorheriges Theme der aktuellen Seite, sofern mehrere vorhanden |
| Tap auf Reset-Guthaben | Detailoverlay der gelieferten Reset-Guthaben, Tap auf Zurück schließt |
| Tap auf Credits | Optional Detailoverlay mit Zustand/Betrag |
| Tap auf Fokus | Start/Pause/Fortsetzen, separate Beenden-Aktion |
| Tap auf Status | Datenalter, Verbindung, Aktualisieren, Setup |
| Kurzdruck Toptaste (V1.1) | Global Fokus starten/pausieren/fortsetzen, unabhängig von angezeigter Seite |
| Langer Tastendruck (V1.1) | Fokus-Seite öffnen, keine Guthabenaktion |

Gesten auf Release klassifizieren. Startwerte: längere Achse ≥ 35 px und ≥ 1,4 × kürzere Achse, Tap < 12 px; Druck-Schwelle und kurze Aussetzer resistiver Touch-Messung am Gerät abstimmen. Eine Touch-Sequenz löst maximal eine Aktion aus. Keine versehentlichen Taps aus Swipes. Overlays bekommen ihre eigene Eingabebehandlung. Letzte Seite, Theme je Seite und Helligkeit speichern (gebündelt, nicht in jedem Frame).

### Codex – Theme A: Clean

Dunkler, ruhiger Bildschirm, große helle Werte, dezente Sekundärtexte. Balken zeigen immer **verbleibende** Quote; nicht „verbraucht“ und „verbleibend“ mischen. Grün/neutral ab 30 %, amber unter 30 %, rot unter 10 %. Zahlen und Status bleiben auch ohne Farbe eindeutig.

Verbindlicher Layout-Rahmen für 320 × 240 Pixel (an echte Schriftmetriken anpassen):

| Bereich | y (px) | Inhalt |
|---|---:|---|
| Kopf | 0–29 | Codex, kontospezifisches Label, Verbindungsstatus |
| 5h | 30–87 | Label, großes Restprozent, Balken, nächster Reset |
| Woche | 88–145 | Label, großes Restprozent, Balken, nächster Reset |
| Zusatzguthaben | 146–177 | Credits: Betrag, verfügbar, leer/nicht verfügbar oder unbekannt |
| Banked resets | 178–219 | „Resets: 2“, „Verfall: 23.12. 18:00“ oder relative Anzeige |
| Fuß | 220–239 | Alter der Daten / aktiver Fokus-Timer, Seitennavigation falls Platz |

Keine Online-Daten im UI erfinden. Wenn eine Information fehlt, explizit „—“ bzw. „unbekannt“. Beispielanzeigen sind Mock-Daten. Kurze Zeitfenster als Countdown und längerfristige als Datum/Uhrzeit; alle Zeiten in Europe/Berlin mit Sommerzeit. Bei weniger als 1 % Rest nicht fälschlich 0 % anzeigen; bei erreichten 0 % klar. Wenn Platz für Guthabenbeträge knapp ist, im Hauptbild kurz darstellen und im Detail vollen gelieferten Betrag zeigen.

### Codex – Theme B: Retro

Eigenständige Anlehnung an Bürosoftware der 1990er: hellgraue Flächen, kräftiger blauer Titelbereich, Pixel-Look, selbst gezeichnete kleine Büroklammer-Assistentenfigur (Clippy-inspirierte Idee, keine extrahierten Original-Assets), einfache segmentierte Balken. Mimik optional abhängig vom niedrigsten bekannten Restprozent. Alle vier Kernwerte (5h, Woche, Credits, Resets inkl. Verfall) weiterhin auf der Hauptseite, nicht hinter einer Animation. Dieselben Daten und identischen Bedeutungen wie Theme A. Keine Dekoration, die Zahlen verdrängt. Assets klein halten.

### Reset-Detail

Zeige Gesamtanzahl, Liste bekannter verfügbarer Einträge nach Verfall aufsteigend, lokale Ablaufzeit und optional Titel. Darstellung bei unbekanntem Ablauf oder unvollständiger Liste explizit kennzeichnen. In V1 ist die Seite **rein lesend**: keine Schaltfläche zum Einlösen, keine automatische Einlösung, kein Kauf und keine Änderung von Limits. Ein verstrichener Verfall löst lediglich einen neuen Abruf aus.

### Fokus – unabhängig von der Bridge

- Auswahl 25 min / 50 min, letzte Auswahl speichern. Zustände idle, running, paused, finished.
- Zentraler großer Countdown, Fortschrittsanzeige, klare Touch-Aktionen. Keine blockierenden Delays.
- Timer läuft auch bei anderer Seite, Netzverlust und gedimmtem Display. Monotone Zeitbasis verwenden (ESP-Timer oder rollover-sichere millis-Differenz), niemals NTP-Wanduhr für laufende Dauer. Nach Stromverlust im MVP bewusst im Idle starten; Dauerwahl bleibt gespeichert.
- Fertig: dezentes sichtbares Signal, optional kurzer Ton nur wenn konfiguriert; Standard lautlos fürs Büro. Keine Outlook-/Teams-Statusänderung im MVP.

## 5. Codex-Kontodaten – offizielle Anbindung

Die von Christopher als „Redemption Tokens“ bezeichneten Einheiten entsprechen **banked resets** bzw. **rate-limit reset credits**. Sie sind getrennt von normalen Nutzungs-Credits und von den regelmäßig zurückgesetzten Quoten.

Stand der Recherche: Der offizielle Codex App Server stellt dafür `account/rateLimits/read` bereit. Die aktuelle Dokumentation enthält auch Anzahl und Verfallsdaten der verfügbaren Reset-Guthaben. Die Daten können je nach Account, Workspace, Serverantwort und Codex-Version fehlen.

### 5.1 App-Server-Adapter

- Installiere und pinne eine stabile Codex-CLI-Version mit Unterstützung für Reset-Guthaben. Dokumentiere `codex --version`; prüfe das tatsächlich verwendete Protokoll mit `codex app-server generate-json-schema --out ./schemas`. Nutze die generierte Version, nicht blind das aktuelle GitHub-main-Schema.
- Starte `codex app-server` als nicht privilegierten Subprozess mit JSON-RPC über stdio (eine JSON-Nachricht pro Zeile). Keine öffentlich zugänglichen App-Server-Ports. Dediziertes CODEX_HOME pro Konto, getrennt von existierenden CLI-/IDE-Anmeldungen. Behandle Auth-Datei/Keyring entsprechend der dokumentierten CLI-Version; dauerhaftes geschütztes Volume für Container, nicht im Image.
- `initialize` mit eigener clientInfo, danach `initialized`. Korrelierte IDs und Timeouts, kontinuierliches Einlesen der Notifications, stderr separat, kontrolliertes Restart/Backoff bei Prozessende, keine Ausgabe von rohen Auth-/Kontodaten ins Log.
- `account/read` zum Zustand und zulässigen Auth-Verfahren. Für Anmeldung mit ChatGPT `account/login/start` und Typ `chatgptDeviceCode`; Verifikations-URL und Gerätecode anzeigen, Nutzer bestätigt die Anmeldung auf Handy/PC beim offiziellen Dienst. Abschluss anhand `account/login/completed` und anschließendem Account-Read prüfen. Code nicht loggen/persistent speichern; abgelaufenen Code entfernen. Gerätecode-Login kann durch Kontoeinstellungen/Admin eingeschränkt sein. Fallback: dokumentierter interaktiver CLI-Login auf Bridge-Host mit demselben CODEX_HOME (Container-/Browser-Callback korrekt beachten). Kein Passwortformular und kein API-Key-Ersatz für ChatGPT-Abonnementlimits.
- MVP: Login zunächst als lokale Admin-CLI, danach Display-Anzeige des Device-Codes als Setup-Erweiterung, nur auf expliziten Nutzerwunsch und über gesicherte/verifizierte Geräteverbindung. Keine öffentliche Login-API. Logout bzw. Profilwechsel löscht den betreffenden UI-Cache sofort.
- `account/rateLimits/read` bei Start, nach erfolgreichem Login, auf explizites Refresh, regulär ca. alle 120 s. Bei `account/rateLimits/updated` einen koaleszierten vollständigen Abruf anstoßen, falls passend; Notification kann unvollständig sein. Keine parallelen Duplikat-Abrufe. Bei 429/Netzfehlern Backoff mit Jitter und Retry-After falls verfügbar; bei Auth-Fehler gezielt Reauth-Zustand.
- Nur Account-/Usage-Leseoperationen sowie die vom Nutzer ausgelöste Anmeldung. Keine Threads, Turns oder Modellanfragen für den Abruf erzeugen. Methoden zum Einlösen von Guthaben oder zum Versenden von Credit-Nudges sind ausgeschlossen.

### 5.2 Mapping der Quoten

| Quelle (App-Server-Response) | Ziel |
|---|---|
| `rateLimitsByLimitId.codex` | bevorzugter Codex-Bucket |
| `rateLimits` | Fallback, wenn kompatibler Codex-Bucket |
| `primary`, `secondary` | anhand `windowDurationMins` den Fenstern zuordnen |
| `usedPercent` | Rest = 100 − usedPercent, Anzeige auf 0–100 begrenzen, ungültige Werte markieren |
| `resetsAt` | Unix-Sekunden UTC, optional |
| `rateLimitReachedType` | expliziter Limit-/Accountstatus, wenn geliefert |
| `credits` des passenden Snapshots | zusätzliche Nutzungs-Credits |
| `rateLimitResetCredits` am Response-Root | Anzahl und Details der Banked Resets |

5 h = 300 Minuten; Woche = 10.080 Minuten. Andere Fenster nicht in 5 h/Woche umbenennen. Wenn Dauer fehlt, keine voreilige Zuordnung; nur verwenden, wenn das installierte Protokoll die Bedeutung eindeutig festlegt. Keine Buckets summieren. Nach Überschreiten eines regulären Reset-Zeitpunkts nicht eigenmächtig 100 % anzeigen, sondern neue Messung abwarten. Fehlende Werte sind nicht gleich Null. Bei erreichter Quote nicht daraus ableiten, dass ein Account sicher blockiert bzw. wieder freigeschaltet ist, wenn der Dienst einen separaten Accountstatus liefert.

### 5.3 Nutzungs-Credits

Im aktuellen Schema enthält `CreditsSnapshot` `hasCredits`, `unlimited`, optional `balance` als Text. Live-Bedeutung anhand installierter Version und offizieller CLI-Anzeige überprüfen; insbesondere `hasCredits=false` nicht automatisch mit numerischem Kontostand 0 gleichsetzen.

- `unlimited=true` → „Unbegrenzt“.
- Gültiger expliziter Betrag >0 → „123,45“ bzw. „123,45 Credits“. Nullwert als expliziter Betrag 0 → „Leer“.
- `hasCredits=true`, kein Betrag → „Verfügbar“, keine ausgedachte Summe.
- `hasCredits=false`, kein Betrag → „Nicht verfügbar“ (nicht „0 Credits“).
- Fehlender/null Credit-Snapshot oder unauflösbare Widersprüche → „Unbekannt“.
- Depletion/Spend-Control-Hinweise beachten, falls der Dienst sie liefert. Keine Umrechnung in EUR/USD oder Modelltoken, keine Schätzung des Geldwerts.

### 5.4 Banked Resets (neue Hauptanforderung)

Offizielle Response beinhaltet optional `rateLimitResetCredits.availableCount` und `rateLimitResetCredits.credits`. Gelieferte Detailobjekte enthalten u. a. `status`, `expiresAt`, `grantedAt`, `title`, `resetType` sowie eine interne ID. ID nicht an das Display weitergeben. Rohschema und Status-Enum anhand der verwendeten CLI-Version verifizieren.

- `availableCount` ist maßgebliche Anzahl und darf nicht aus der Anzahl der Detailzeilen neu berechnet werden.
- Fehlende/null Summary → unbekannte Anzahl. Expliziter Count 0 → „0 Resets“; kein Ablaufdatum nötig.
- `credits=null` → Details unbekannt; bei 2 Resets also „2 Resets / Verfall unbekannt“.
- `credits=[]` → keine gelieferten Detailzeilen; bei positivem Count nicht die Anzahl verändern (inkonsistente/unvollständige Details markieren).
- Details können limitiert sein. Nur tatsächlich als verfügbar gemeldete Einträge für nächsten **bekannten** Verfall berücksichtigen, nicht konsumierte/abgelaufene Einträge. `expiresAt=null` bedeutet unbekannte Ablaufzeit, nicht unbegrenzt.
- Countdown aus Zeitstempel bilden, nicht aus vermeintlich pauschaler Gültigkeit. Verfallswarnung z. B. ≤48 h amber, ≤24 h rot. Warnung rein informativ, keinerlei Handlungsautomatik.
- Bei Count > Anzahl gültiger Details oder unvollständiger Ablaufzeit eines verfügbaren Eintrags Displaytext „Bek. Verfall“ oder gleichwertig und Detailhinweis, statt einen sicheren frühesten Verfall zu behaupten.
- Bei lokal erkanntem Ablauf eines noch als verfügbar gelieferten Eintrags sofort koaleszierten neuen Abruf versuchen. Solange keine neue Antwort vorliegt, „Verfall erreicht / aktualisieren“ und zuletzt gemeldeten Count als solchen kennzeichnen. Keine eigenmächtige Reduktion der Count-Angabe; bei ungültiger Uhrzeit keine Countdown-Berechnung.
- Die verschiedenen Reset-Arten unterscheiden: hier gespeicherte kostenlose Einmal-Resets anzeigen, nicht automatische globale Aktionen als verfügbares Guthaben zählen. Aktuelle Einlösebedingungen sind nicht Teil der Firmware-Logik.

## 6. Eigene Bridge-API und Datenvertrag

Stabile versionierte API, vom OpenAI-Schema entkoppelt. ESP32 erhält nur normalisierte Anzeigeinformationen. Die Bridge pollt den Provider, der ESP32 den Cache der Bridge; N Display-Geräte multiplizieren nicht die OpenAI-Abrufe.

| Route | Zweck |
|---|---|
| GET /healthz | Liveness ohne Konto- oder Konfigurationsinformationen |
| GET /api/v1/snapshot | Vollständiger aktueller Anzeige-Snapshot, authentifiziert |
| POST /api/v1/refresh | Refresh in Queue, authentifiziert/rate-limited, kein Guthabenverbrauch |
| Lokaler Admin-CLI-Befehl | Login, Logout, Status, gecachte Daten prüfen |
| Geschützte Setup-Schnittstelle (optional) | Device-Code-Login auf dem Display, nach Grundfunktion |

Beispiel für einen normalisierten Snapshot – **ausschließlich synthetische Testwerte**. UTC-Zeiten als ganzzahlige Unix-Sekunden. `fetched_at` = Zeitpunkt des letzten erfolgreichen vollständigen Provider-Abrufs, nicht API-Request-Zeit.

```json
{
  "schema_version": 1,
  "source": "mock",
  "account": {"id": "work", "label": "Arbeit", "plan": "plus"},
  "connection": {"state": "ok", "fetched_at": 1797595200},
  "codex": {
    "five_hour": {"remaining_percent": 87, "reset_at": 1797609600},
    "weekly": {"remaining_percent": 41, "reset_at": 1797955200},
    "credits": {"state": "available", "balance": "125.50"},
    "banked_resets": {
      "available_count": 2,
      "details_complete": true,
      "next_known_expiry_at": 1798048800,
      "items": [
        {"title": "Rate-Limit-Reset", "expires_at": 1798048800},
        {"title": "Rate-Limit-Reset", "expires_at": 1798653600}
      ]
    }
  },
  "calendar": {"state": "disabled", "events": []}
}
```

Normative Regeln zusätzlich zum Beispiel:

- `schema_version`: Integer 1. `source`: live oder mock. Mock-Daten IMMER sichtbar kennzeichnen, nie lautlos als Live-Fallback verwenden.
- `account` bezieht sich nur auf das gewählte lokale Profil, keine E-Mail/IDs aus Auth-Tokens. `plan` nullable. Unverwechselbares lokales Profil-Label; bei Logout/Wechsel Daten des anderen Profils sofort entfernen.
- `connection.state`: ok, stale, offline, auth_required, loading, error; `fetched_at` nullable. Schema-konforme Fehlerzustände auch dann liefern, wenn noch kein Snapshot vorliegt. Geräte-WLAN-/Bridge-Fehler sind separat auf ESP32 erkennbar.
- `codex` kann null sein; Fensterobjekte oder deren einzelne Werte können null sein. Nur finite Prozente zwischen 0 und 100 ausgeben, ungültige Providerwerte als unbekannt kennzeichnen. `reset_at` nullable.
- `credits.state`: available, empty, unlimited, unavailable, unknown. `balance` nullable Text (expliziter 0-Wert erlaubt).
- `banked_resets.available_count`: nichtnegative Ganzzahl oder null. `details_complete`: bool (true nur wenn die Anzahl der gültigen Detailobjekte zum Count passt und alle Ablaufzeiten bekannt sind; Count 0 darf true sein). `next_known_expiry_at`: nullable; `items`: mindestens leer, maximal konfiguriertes Limit, bei Kürzung details_complete=false. Items enthalten nur freigegebene Anzeigefelder. Keine IDs zum Einlösen.
- `calendar.state`: disabled, ok, stale, auth_required, error; `events`: Liste mit Start/Ende UTC, optional Titel für spätere Erweiterung. Keine Kalenderdaten für MVP erforderlich.
- Für den ESP32 Marker bei unbekannten Feldern und Fehlerzuständen; unbekannte neue JSON-Felder ignorieren, inkompatible Major-Version ablehnen. Payload- und Stringgrößen beschränken (Ziel max. 8 KiB), abgeschnittene Texte visuell markieren. Core-Werte nicht durch Detailtrunkierung verlieren.
- Erstelle JSON-Schema für eigene API, Beispiele und Testfixtures im Repository. Teste beide Seiten gegen die gleichen Fixtures.

## 7. Netzwerk, Betrieb, Sicherheit und Offline-Verhalten

- WLAN 2,4 GHz; Geräte-Konfiguration zunächst per ignorierter lokaler Konfigurationsdatei oder serieller USB-Setup-Routine, danach NVS. Für bequemere Nutzung lokaler SoftAP-Setup-Modus mit gerätespezifischem temporärem Passwort und begrenzter Lebensdauer, oder anderes gleichwertiges lokales Provisioning. Kein dauerhaft offenes WLAN; Zugangsdaten nicht loggen. Captive Portal übernimmt ggf. Konfiguration, nicht ChatGPT-Anmeldung.
- HTTPS mit Zertifikatsprüfung (eigene vertrauenswürdige CA oder öffentlich vertrauenswürdige Zertifikate). Kein insecure TLS in der Produktivkonfiguration. Authentifizierung Bridge-API via individueller widerrufbarer Gerätekennung mit zufälligem Bearer-Secret; Secret getrennt von ChatGPT-Token. HTTP nur explizit für lokale synthetische Mock-Daten. Adminzugriff getrennt halten. Für den Büro-Einsatz keine Live-Daten über ungeschütztes HTTP.
- NTP zur Darstellung der lokalen Uhr; TZ-Regel für Europe/Berlin, Winter-/Sommerzeit testen. Bei unsicherer Zeit „Zeit nicht synchron“ und keine Verfallsversprechen. Laufender Fokus bleibt korrekt.
- ESP32 Snapshot-Abruf alle 30 s als Default (kein direkter OpenAI-Abruf), mit Timeouts und Backoff. Netzwerkoperationen in unabhängiger Task oder andere nicht blockierende Architektur; UI, Touch und Timer jederzeit reaktionsfähig. Daten-Übergabe als konsistenter Snapshot, keine konkurrierenden TFT-Zugriffe.
- Bridge als Cache, zunächst im RAM. Letzte erfolgreiche Werte bei temporären Fehlern behalten und deren Alter anzeigen. Stale nach beispielsweise >5 min ohne erfolgreichen Provider-Abruf unabhängig vom ESP-Poll; längere Offlinezeit deutlich kennzeichnen. Keine Erfolgsmeldung bei alter Antwort. Bei Login/Auth-Fehler „Anmeldung erforderlich“, keine fremden oder nicht länger autorisierten Cachewerte; bei Logout löschen.
- Wi-Fi-Reconnect, Bridge-Restart und Wiederanmeldung ohne Firmware-Neustart möglich. Ohne Daten bei Boot neutrale Lade-/Fehleransicht. Keine Dummywerte im Live-Modus. Kein Schreiben jedes Polls in NVS (Flashverschleiß, Datenschutz).
- Kein ungeschützter Internetzugang, keine Tokens/Passwörter in Git, Logs, Screenshots oder Telemetrie. Keine Nutzung fremder Sessions. Isolierter Auth-Speicher, Zugriffsbeschränkung, .gitignore, Secret-Rotation und nachvollziehbare Logout-Prozedur. Keine persistente Historie von Arbeitsdaten nötig.
- Helligkeitswahl, optional Nacht-Dimmung/Display-Off; Touch bzw. optionale Taste weckt Display. Fokus wird durch Dimmung nicht pausiert. OTA und verschlüsselte Flash-/NVS-Speicherung als spätere Hardening-Option prüfen; kein Secure-Boot/eFuse-Setup ohne Nutzerentscheidung.

## 8. Task-Reihenfolge und Abnahme

| Task | Priorität | Abhängigkeit | Ergebnis / Abnahme |
|---|---|---|---|
| T00 | MVP | – | Repo analysieren/anlegen, Stack und Revisionen dokumentieren, Versionen pinnen, Bedien-/Datenschutzentscheidungen festhalten |
| T01 | MVP | T00 | Beide Firmware-Profile bauen; Testbild, Text, Touch-Rohwerte, Kalibrierung und Rotation auf realem Board prüfen oder Testanleitung liefern |
| T02 | MVP | T01 | Seiten-/Theme-Router, Clean- und Retro-Codex-Seiten, Credit- und Reset-Overlay; Mock auf Gerät ohne Backend verfügbar |
| T03 | MVP | T00 | FastAPI-Bridge, normalisierte DTOs, JSON-Schema, Mock-Provider, fixtures und Status-API |
| T04 | MVP | T03 | Codex-CLI-App-Server-Adapter mit Prozesslifecycle, Anmeldung, Schema-Abgleich, Polling, Credits/Banked-Reset-Mapper und Fehlerfällen |
| T05 | MVP | T02,T04 | ESP32-Netzwerkclient, HTTPS, Geräte-Auth, Provisioning, aktualisierte Live-Anzeige und Offline-Status |
| T06 | MVP | T02 | Fokus-Seite, monotone Uhr, lokaler Timer; gleiche Controller-Schnittstelle für spätere physische Taste |
| T07 | MVP | T02–T06 | End-to-end-Test, Docker Compose, Start-/Flash-/Setup-Anleitung, Fehler- und Stromverlusttests |
| T08 | V1.1 | T06 | Physischer GPIO-Taster, entprellt, globale Fokus-Aktion, keine Reset-Einlösung |
| T09 | V1.1 | T04,T05 | Mehrfachkonten via getrennte CODEX_HOME und Adapterinstanzen; Umschalt-UI, sichere Cache-Isolation |
| T10 | V1.1 | T05 | Kalender-Provider und Outlook-Seite; delegierter Read-only-Zugriff über Microsoft Graph bei erlaubter App-Registrierung/Consent |
| T11 | später | T05 | Optionaler PC-Agent, minimales Statusmodell und Heartbeat, als eigener Provider |
| T12 | später | T07 | Weitere Themes, OTA/Aktualisierungsmechanismus, Energie-/Hardware-Optimierungen |

### Tests verpflichtend

Automatisiert (pytest, host-native C++ für Logik soweit möglich, beide Firmware-Builds; keine echten Guthabenaktionen):

- 87 % rest aus 13 % used; 0 %, 100 % und kleiner Rest; Zeitfenster vertauschte Reihenfolge, Dauer fehlt, fremder Bucket, Reset liegt in Vergangenheit, kein Snapshot.
- Credits positiv, explizit 0, unlimited, verfügbar ohne Betrag, false ohne Betrag, null, widersprüchliche Felder.
- Banked Resets: count 0, 1, mehrere unsortierte Verfälle, fehlende Summary, count-only, abgeschnittene Details, leeres Array bei positivem Count, null expiresAt, verbrauchte/abgelaufene Einträge, bereits erreichter Zeitstempel, Zeit nicht synchron, DST und 48/24h-Warnung. Count bleibt maßgeblich; frühester Verfall aus bekannten verfügbaren Details; keine implizite Einlösung.
- JSON-RPC: initialize/initialized, Login-Erfolg/-Abbruch/-Fehler (Mocks), Notifications während Request, Timeout, malformed response, Prozessausfall, Rate-Limit, Reauth, Datenalter.
- API: Auth fehlt/falsch, gültig, Refresh-Spam, Payload-Grenzen, alter Cache, Versionsinkompatibilität; kein Secret/Reset-ID im Response oder Log.
- Touch: Tap / horizontale / vertikale / diagonale Geste / Aussetzer / UI-Overlay; pro Geste höchstens eine Aktion. Theme-Wechsel ändert keine Daten.
- Fokus: Start/Pause/Resume/Ende, 25/50, Timer über Seitenwechsel und WLAN-Ausfall; monotone Zeit und Zeitumstellung.
- Logout/Kontowechsel: keine Anzeige alter Kontodaten. Mock bleibt sichtbar markiert.

Manuell auf E32R28T:

- Display 320 × 240, korrekte Orientierung/Farben, keine abgeschnittenen Labels oder Werte; alle Kernwerte auf beiden Themes sichtbar. Prüfe lange Credit-Beträge, unbekannte Werte, zweistellige Reset-Anzahl, lange Verfallsanzeige. Fotos/Screenshots mit Mock-Daten dokumentieren.
- Touch bis in alle vier Ecken, je 20 horizontale/vertikale Swipes ohne Fehlauslösung. UI reagiert bei ausgefallenem Netzwerk.
- Verbindungsunterbrechung, Bridge-Restart, WLAN wieder ein, Power-Cycle, persistente Helligkeit/Kalibrierung; 2 h Dauerlauf ohne Reset oder fortschreitenden Speicherverlust (freien Heap tracken).
- Live-Abnahme im eigenen Konto: Kontobezeichnung, Quoten, reguläre Resetzeiten, Credit-Zustand, Reset-Anzahl und Verfallsdaten mit Codex Usage Settings bzw. /usage vergleichen. Falls der Account keine verfügbaren Reset-Guthaben oder Details liefert, diesen Fall dokumentieren und positive Fälle mit Fixtures prüfen. Keine echten Resets einlösen, nur vergleichen.

## 9. Repository-Vorschlag und erwartete Lieferobjekte

```text
desk-display/
  firmware/
    platformio.ini
    include/boards/             # original, -1, configuration
    src/
      main.cpp
      hal/                      # display, touch, optional button
      ui/                       # pages, themes, overlays, navigation
      data/                     # bridge client, snapshot
      focus/                    # pure timer state machine
      config/
    test/
  bridge/
    pyproject.toml
    app/
      main.py
      models.py
      providers/                # interface, mock, Codex app-server
      services/                 # auth, polling, cache
    tests/
    Dockerfile
  contracts/
    snapshot-v1.schema.json
    fixtures/
  docs/
    HARDWARE.md
    SETUP.md
    SECURITY.md
    STATUS.md
    BACKLOG.md
  compose.yaml
  .env.example
  .gitignore
  README.md
```

Die README muss konkrete Startbefehle für lokale Mock-Bridge, echten Codex-Login, Live-Bridge, Tests, Build und Upload enthalten (PlatformIO und Arduino-IDE). Pin-Konfiguration und Bibliotheksversionen müssen lokal/reproduzierbar sein; eine dokumentierte Arduino-IDE-kompatible Sketch-Struktur bzw. reproduzierbarer Export ist erforderlich, ohne zwei unabhängig gepflegte Firmwares zu erzeugen. Erstelle Beispielkonfigurationen ohne echte Adressen/Passwörter. Dokumentiere Synology-Deployment inkl. Mount-Berechtigungen, Auth-Persistenz, Reverse Proxy/TLS, abgesicherter Erreichbarkeit. Keine Annahme eines vorhandenen Firmennetz-VPN.

### V1.1: zusätzliche Integrationen

Outlook: über Microsoft Graph v1.0 `/me/calendarView`, delegiert `Calendars.ReadBasic` soweit ausreichend, mit erlaubter App-Registrierung und Nutzer-/Admin-Consent. Keine Mail-, Schreib- oder Vollzugriffsrechte. Zeitbereich heute bis z. B. sieben Tage, laufende und nächste drei relevante Einträge, wiederkehrende Einzeltermine berücksichtigen, Zeitzone korrekt, optional nur Uhrzeit und „Belegt“ (Default für vertrauliche Arbeitsdaten), Betreff erst nach Opt-in. Keine Kalenderdaten auf private Server verlagern ohne Freigabe. Bei fehlender Verbindung/Consent eindeutiger Status; Codex und Fokus bleiben nutzbar.

Account-Wechsel: jedes Profil eigene Auth, Login-Lebensdauer, Cache und Provider. Nur das ausgewählte Profil ans Gerät senden. Geschäftliches und privates Codex niemals stillschweigend mischen; Profile eindeutig beschriften.

PC-Agent: eigenes optionales Programm, später z. B. laufender Task/wartet auf Interaktion und Heartbeat. Kein Abgriff fremder Desktopfenster, kein Auth-Token-Export. Ein ausgeschalteter PC darf Live-Codex-Limits bei erreichbarer Always-on-Bridge nicht beeinträchtigen.

## 10. Offizielle Quellen für die Umsetzung

Stand der Prüfung: 18.12.2026. Relevante Details zum tatsächlichen Zeitpunkt der Implementierung erneut gegen die gepinnte Version prüfen.

1. [Codex App Server – offizielles Protokoll](https://learn.chatgpt.com/docs/app-server), insbesondere Auth, Device-Code-Login, Rate Limits, Reset-Guthaben, Schema-Generierung.
2. [GetAccountRateLimitsResponse – offizielles Codex-Repository](https://github.com/openai/codex/blob/main/codex-rs/app-server-protocol/schema/json/v2/GetAccountRateLimitsResponse.json) (main ist beweglich; generiertes Schema der installierten CLI ist maßgeblich).
3. [Offizielle Codex-TUI-Darstellung von Rate Limits und Credits](https://github.com/openai/codex/blob/main/codex-rs/tui/src/status/rate_limits.rs).
4. [OpenAI Help Center – How resets work in Codex](https://help.openai.com/en/articles/20001498-how-resets-work-in-codex) – Produktbedeutung und Verfall von banked resets.
5. [LCDWIKI E32R28T](https://www.lcdwiki.com/index.php?title=2.8inch_ESP32-32E_Display) (Original, Datenpaket und Herstellerbeispiele).
6. [LCDWIKI E32R28T Pinbelegung](https://www.lcdwiki.com/res/E32R28T/2.8inch_E32R28T_E32N28T_ESP-IDF_Demo_Instructions.pdf).
7. [LCDWIKI E32R28T-1 Handbuch](https://www.lcdwiki.com/res/E32R28T-1/2.8inch_ESP32-32E_E32R28T-1_E32N28T-1_User_Manual.pdf) (ST7789P3).
8. [Arduino-ESP32](https://docs.espressif.com/projects/arduino-esp32/en/latest/), [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI), [XPT2046_Touchscreen](https://github.com/PaulStoffregen/XPT2046_Touchscreen).
9. [Microsoft Graph: calendarView](https://learn.microsoft.com/graph/api/user-list-calendarview) (V1.1).

**Noch nicht verifiziert:** die tatsächlich gelieferte PCB-/LCD-Revision, Firmware-/Flashgröße, Touch-Kalibrierung, Live-Felder des konkreten ChatGPT-Kontos, Erreichbarkeit der Bridge vom Arbeitsplatz und der optionale Taster. Diese Punkte als echte Abnahmeschritte behandeln, nicht als bereits vorhandene Funktion.
