# DeskJockey direkt einrichten

Der Standalone-Modus benötigt im laufenden Betrieb **keine Bridge und keinen PC**, aber WLAN/Internet für aktuelle Kontodaten. Fokus, Themes und Bedienung laufen lokal. Der direkte Codex-Zugriff ist experimentell; siehe ARCHITECTURE-UPDATE.md.

## Am Display starten

Für das DJ-28 mit ILI9341 das Profil `dj28-ili9341-standalone` verwenden. Die Einrichtung erscheint nach der Touch-Kalibrierung automatisch. Später über die Titelleiste und **Konto verbinden** öffnen. Bei gespeichertem WLAN direkt mit der Kontoanmeldung beginnen.

### WLAN zum ersten Mal einrichten

1. Den WLAN-QR-Code auf dem Display mit dem Handy scannen. Dem temporären DeskJockey-WLAN auch ohne Internetzugang beitreten. Alternativ WLAN-Name und Passwort vom Display übernehmen.
2. Am Display **Weiter** antippen und den zweiten QR-Code scannen oder **https://192.168.4.1** öffnen. Den angezeigten Anfang des SHA‑256-Fingerabdrucks mit dem lokalen Gerätezertifikat vergleichen. Bei Abweichung abbrechen.
3. Die Display-PIN im Browser eingeben, den Namen und das Passwort des heimischen 2,4-GHz-WLANs eintragen und **Privates WLAN verbinden** antippen. Der Direktmodus ist voreingestellt. Nach erfolgreicher Verbindung schließt das Setup-WLAN. Das Handy wieder mit dem Internet verbinden.

### WLAN wechseln, auch unterwegs

#### Arbeitsnetz zu Hause hinterlegen

1. Lass den DJ-28 im privaten WLAN. Tippe auf die Titelleiste und auf **Web-Setup**. Öffne [deskjockey.local](https://deskjockey.local) auf einem Rechner oder Handy im selben Netz. Vergleiche den Zertifikatsfingerabdruck mit dem Display und gib die Display-PIN ein.
2. Unter **Primär / Privat** siehst du das bisherige WLAN. Trage unter **Sekundär / Arbeit** den genauen Namen und das Passwort des zweiten 2,4-GHz-Netzes ein und tippe auf **Arbeitsnetz speichern**.
3. Warte auf die Speicherbestätigung. Das Arbeitsnetz muss dafür nicht in Reichweite sein. Geprüft werden die Zugangsdaten erst beim Verbindungsversuch. Die aktuelle Verbindung, die Datenquelle und die Anmeldung bleiben erhalten.

Der DJ-28 versucht beim Start zuerst Privat, nach etwa 16 Sekunden Arbeit. Die beiden Netze brauchen unterschiedliche Namen. Wenn du das Arbeitsnetz erneut speicherst, ersetzt du nur den zweiten Eintrag. **Primär / Privat ändern** prüft dagegen die Verbindung und unterbricht dazu das aktuelle WLAN.

#### Wenn kein gespeichertes WLAN erreichbar ist

Nach rund 32 Sekunden Verbindungsversuch erscheint der Setup-QR-Code automatisch. Du kannst ihn auch über **WLAN wechseln** öffnen. Dabei pausiert die Verbindung zu anderen WLANs.

1. Scanne den Code und bleibe trotz fehlender Internetverbindung im temporären DeskJockey-WLAN. Alternativ gib den Namen und das Passwort vom Display manuell ein.
2. Tippe am Display auf **Weiter**. Öffne die lokale HTTPS-Seite über den zweiten QR-Code, prüfe den Fingerabdruck und gib die Display-PIN ein.
3. Für das Arbeitsnetz wähle **Speichern und jetzt verbinden**. Bei Erfolg endet das Setup-WLAN. Die Browserseite kann dabei die Verbindung verlieren. Bei einem fehlgeschlagenen Test bleibt das bisherige Profil erhalten.

**Zurueck** beendet das Setup-WLAN. Nach zehn Minuten schließt es automatisch. Der DJ-28 versucht anschließend wieder, ein bekanntes Netz zu erreichen. Für aktuelle Limits braucht das Netz Internetzugang. Unterstützt werden persönliche WLAN-Passwörter, keine Unternehmensanmeldung mit Benutzername und Zertifikat und keine vorgeschaltete Browser-Anmeldung.

**Erweitert** ist nur für Änderungen an Kontobezeichnung und Datenquelle nötig. Ein Wechsel zwischen Direkt und Bridge entfernt die lokale Anmeldung.

### Konto im Browser bestätigen

1. Nach der Zeitsynchronisation **QR-Code anzeigen** antippen. Der ESP32 fordert einen kurzlebigen Code an. Das kann einige Sekunden dauern.
2. Den QR-Code scannen oder [die Geräteanmeldung](https://auth.openai.com/codex/device) im Browser öffnen. Nur den selbst angeforderten Code vom eigenen Display bei OpenAI eingeben. Die Geräteanmeldung muss im Konto bzw. Workspace freigegeben sein. Der QR-Code enthält nur die URL. Beim üblichen neunstelligen Code sind Ziffern türkis und Buchstaben weiß. Die Null hat einen Schrägstrich.
3. Sobald die ersten Limitwerte eintreffen, schließt sich der Assistent und zeigt die Codex-Übersicht. Bei einem abgelaufenen Code die Anmeldung neu starten. **Zurueck** blendet den Assistenten aus. Ein laufender Anmeldeversuch bleibt bis zum Ablauf oder Abmelden aktiv.

Die PIN für **Web-Setup** ist unabhängig vom OpenAI-Code. Die lokale Oberfläche unter **https://deskjockey.local** bleibt für Einstellungen und Abmeldung verfügbar. Das PIN-Fenster gilt zehn Minuten. Den [PC-Helfer](BROWSER-SETUP-HELPER.md) gibt es optional für Konten ohne Gerätecode. Passwörter, PIN und Codes niemals in Chat oder Protokolle übernehmen.

## Konto und Einstellungen

Tippe oben auf die Titelleiste. Unter **Konto wechseln / abmelden** gibt es zwei Möglichkeiten. **Neues Konto per QR** entfernt die bisherige lokale Anmeldung und startet einen neuen Gerätecode. **Nur abmelden** entfernt die gespeicherte Anmeldung und die angezeigten Kontowerte. Vor der Auswahl führt **Zurueck** ohne Änderung zu den Einstellungen. Es gibt jeweils ein aktives Konto. Das bisherige Konto wird beim Wechsel auch dann entfernt, wenn die neue Browser-Anmeldung abbricht. Andere Geräte bleiben angemeldet.

Nach einem erfolgreichen Login sollte in den Einstellungen **Anmeldung gespeichert** stehen. Nach einem Neustart verbindet sich DeskJockey mit dem WLAN und synchronisiert seine Uhr über 0.pool.ntp.org, 1.pool.ntp.org und 2.pool.ntp.org. Anschließend erneuert er die Sitzung und lädt die Limits. Bei **Speicherfehler** die Sitzung vor dem Ausschalten prüfen. Eine widerrufene oder abgelaufene Anmeldung kann einen neuen Gerätecode erfordern.

## Vier Seiten bedienen

Wische nach links für die nächste und nach rechts für die vorige Seite. Von den Limits kommst du mit einem Wisch nach rechts direkt zur Übersicht.

- **Limits** zeigt den Rest für fünf Stunden und die Woche. Unter jedem Limit stehen die Restzeit bis zum Reset sowie Wochentag, Datum und Uhrzeit in Berliner Zeit. Die Restzeit wird auf volle Minuten aufgerundet. In der letzten Minute erscheint „Reset in <1 min“. „Termin erreicht“ bleibt stehen, bis der Dienst einen neuen Termin meldet. Fehlt die Zeitangabe vom Dienst, erscheint „Reset unbekannt“. Bei Retro beginnt die Skala links mit Rot und geht über Orange und Gelb nach Grün. Links unten öffnest du die Credits, rechts das Reset-Guthaben.
- **Fokus** bietet 25 oder 50 Minuten. Der Timer läuft weiter, während du auf einer anderen Seite bist.
- **Uhr** zeigt Ortszeit und Datum für Berlin einschließlich Sommerzeit. Vor der ersten Synchronisation bleiben die Uhrzeit und das Datum offen.
- **Übersicht** zeigt die Uhr links, Fokus rechts und die zwei Limitwerte darunter. Tippe auf einen Bereich, um die Details zu öffnen. Der Timer ändert dabei seinen Zustand nicht.

Vertikal wischen wechselt zwischen Mint, Retro, Signal, Papier und Orbit. Das Gerät merkt sich das Design pro Seite. Über die Titelleiste und **Fuer alle** oben rechts überträgst du es auf alle Seiten. Bei **Alle Seiten** verwenden sie bereits dasselbe Design. Das Gerät speichert die letzte Seite und die Designs nach etwa 1,5 Sekunden. In der Retroansicht öffnet die gesamte blaue Titelleiste die Einstellungen. Die Fenster-Symbole gehören zum Design.

[Displayvorschau mit Beispielwerten](display-preview.png)

## Aktualisierung der Limits

Im Direktmodus startet der ESP32 bei erfolgreichem Betrieb alle 30 Sekunden einen Abruf. Die Dauer der HTTPS-Verbindung zählt mit. Dauert der Vorgang länger als 25 Sekunden, wartet das Gerät nach Abschluss mindestens fünf Sekunden. Es laufen keine zwei Abrufe gleichzeitig.

Bei einem gescheiterten Limitabruf beginnt die Wartezeit mit 60 Sekunden und verdoppelt sich bei weiteren Fehlern auf bis zu 15 Minuten. Ein längeres numerisches `Retry-After` des Dienstes hat Vorrang. Bei Erfolg kehrt das Gerät zum normalen Intervall zurück. In den Einstellungen löst **Aktualisieren** einen zusätzlichen Abruf aus, sofern keine Wartezeit des Dienstes oder Fehlerpause aktiv ist. Eine neue Antwort kann dieselben Werte enthalten, wenn sich die gemeldete Nutzung noch nicht geändert hat.

## Optionale Bridge

Die bisherige Bridge bleibt verfügbar. In den erweiterten Webeinstellungen HTTPS-Basisadresse, individuelles Geräte-Secret und gegebenenfalls eigene CA eintragen; die OpenAI-Anmeldung liegt bei diesem Betriebsmodus weiterhin auf dem Bridge-Host. Für den gewählten Direktmodus bleiben diese Felder leer und es wird kein Bridge-Dienst gestartet.

## Entwicklerbefehle

```sh
.venv/bin/python scripts/prepare_device_tls.py
.venv/bin/pio run -d firmware -e dj28-ili9341-standalone
.venv/bin/pio run -d firmware -e dj28-ili9341-standalone -t upload --upload-port /dev/cu.DEIN_PORT
.venv/bin/python scripts/watch_device.py --port /dev/cu.DEIN_PORT --duration 90
scripts/test.sh
```

Der vorbereitende TLS-Schritt verwendet das gepinnte certifi-Rootset, erzeugt einen lokalen Geräteschlüssel und verändert keinen OS-Vertrauensspeicher. Geräteidentität unter `secrets/` und `device_secrets.local.h` sowie private Firmwareartefakte schützen und nicht veröffentlichen. Das Rootset unter `include/net/trusted_roots.h` ist öffentlich.

Arduino-Export aus derselben Quelle: `scripts/export_arduino.py --profile ili9341 --standalone`; lokale Geräteidentität vorher erzeugen. Das Exportverzeichnis ist ignoriert und enthält bei Standalone ebenfalls private Geräteschlüssel.

## Wenn die Webverbindung abbricht

Nach Firmwareupdates die Seite neu laden, damit die aktuelle Weboberfläche verwendet wird. Sie führt Anfragen nacheinander aus und versucht Statusabrufe nach Verbindungsfehlern mit wachsendem Abstand erneut. Anmeldung/Konfiguration werden bei unklarem Ausgang nicht automatisch nochmals gesendet. Erst den aktuellen Zustand abwarten; gegebenenfalls die gewünschte Aktion erneut auslösen. Eine PIN-Freigabe dient nur der lokalen Verwaltung. Die Geräte-PIN nur in die lokale HTTPS-Seite eingeben; nicht in Logs oder Tickets übernehmen.

## Anmeldestart und Diagnose

Der erste TLS-Aufbau zum OpenAI-Anmeldedienst kann auf DJ-28 rund 15 Sekunden benötigen. „Anmeldung wird vorbereitet“ abwarten. Die Websitzung bleibt dabei erhalten. Vorübergehende Fehler beim nachfolgenden Polling verwerfen einen gültigen Gerätecode nicht sofort; seine ursprüngliche Gültigkeit von höchstens 15 Minuten wird dadurch nicht verlängert.

Entwickler können den gleichen Ablauf gezielt über den physischen USB-Befehl `l` oder `watch_device.py --begin-login --tls-errors` starten. Dies gibt keine PINs, Gerätecodes oder Tokens seriell aus und startet bei normalem Boot keine Anmeldung automatisch. Falls bereits ein Code vorbereitet ist, nach Freigabe der Weboberfläche den dort angezeigten Code auf der offiziellen Seite bestätigen.

## Eigenständigen Abruf prüfen

Bei angeschlossenem USB kann `scripts/watch_device.py` mit der Option `--port` den Status mitlesen. Für den QR-Test keine Login- oder Transportoption verwenden. `authenticated` bestätigt die Anmeldung. Erst wenn zusätzlich `direct_mode`, `live_data` und `has_limits` wahr sind, liegt mindestens ein numerischer Limitwert im Direktmodus vor. Ein weiterer Anstieg von `direct_reads` ohne manuelles Aktualisieren belegt den Folgeabruf. Der Zähler läuft seit dem letzten Start.

Der optionale Test `uv run --script firmware/test/test_qr.py` prüft die QR-Rasterung mit synthetischen Modulen und einem unabhängigen Decoder. Ein Scan am echten Display prüft außerdem ESP32-Encoder und Lesbarkeit.

### Wenn OpenAI auf den Workspace-Admin verweist

Die Freigabe erfolgt bei verwalteten Konten in den Workspace-Berechtigungen durch einen Administrator. Bei persönlichen Konten liegt die Option in den ChatGPT-Sicherheitseinstellungen. Siehe [OpenAI-Anleitung zur Geräteanmeldung](https://learn.chatgpt.com/docs/auth). Ein neuer QR-Code ändert diese Berechtigung nicht. Die Firmware sieht während der ausstehenden Anmeldung auch bei fehlender Freigabe nur den normalen Wartezustand. Erst nach Freigabe erneut im Browser versuchen. Bei abgelaufenem Code einen neuen Code am Display anfordern.


### Wenn die Autorisierung im Browser fehlschlägt

Bei unklarer Eingabe oder nach einem Kontowechsel **Neuer Code** unten rechts antippen. Die Firmware verwirft den bisherigen Versuch lokal und fordert einen neuen Code an. Während einer laufenden Anfrage kann der Wechsel einige Sekunden dauern. Eine bereits bestätigte Anmeldung wird dabei beibehalten. Den Browser-Tab mit der alten Eingabe schließen und den neuen Code ausschließlich auf der offiziellen Seite im gewünschten Konto eingeben. Keine Bilder des Codes teilen. Ein Wechsel des Codes ändert die Konto- und Workspace-Berechtigungen nicht.

## Optionaler Hosttest der Sitzungsspeicherung

Mit einer lokalen mbedTLS-2.28-Installation im Verzeichnis `$MBEDTLS` prüfen die folgenden Befehle die Firmwarefunktionen zum Speichern, Lesen, Rotieren, Wechseln und Löschen. Die NVS-Schnittstelle wird im Speicher simuliert. Der Test verwendet nur synthetische Anmeldedaten.

```sh
c++ -std=c++17 -Ifirmware/test/session -Ifirmware/include -I"$MBEDTLS/include" firmware/test/session/test_store.cpp "$MBEDTLS/library/libmbedcrypto.a" -o .build/test_store
.build/test_store
```
