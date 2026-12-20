# DeskJockey DJ-28 – Hardware und früher Gerätetest

Das angeschlossene Board wurde per USB untersucht: ESP32-D0WD-V3 rev3.1, 4 MiB Flash, CH340 an `/dev/cu.usbserial-110`. Originalflash gesichert und erneut gegen das Board verifiziert. Der LCD-Controller wurde über Register D3 identifiziert: **indiziert 41 00 93 41 → ILI9341**. Das passende Offline-Mock-Profil `dj28-ili9341-mock` ist aufgespielt und startet mit 320×240 sowie Touch-Kalibrierung. Der Nutzer bestätigt die sichtbare Mock-Anzeige; Fünfpunkt-Kalibrierung, Theme-/Seitenwechsel und Fokus-Pause sind im seriellen Protokoll nachgewiesen. Vollständige Farb-/Gesten-/Dauerlaufabnahme bleibt offen. Die gedruckte PCB-Revisionsnummer ist davon getrennt und weiterhin unbekannt.

## LCD-Variante erkennen

| Hersteller-Modell | LCD-Controller | Firmwareprofil |
|---|---|---|
| E32R28T (ohne -1) | ILI9341V | dj28-ili9341 |
| E32R28T-1 | ST7789P3 | dj28-st7789 |

Aufdruck auf Platine/Produktetikett prüfen. Die Metallabschirmung „ESP32-WROOM-32E“, der USB-Chip CH340 und die gemeldete ESP32-Chiprevision **v3.1** unterscheiden die LCD-Varianten nicht. Eine allgemeine PCB-Versionsnummer ist nicht automatisch die LCD-Modellbezeichnung.

Bei unleserlichem Modell kann der Controller mit den bekannten E32R28T-Pins per USB gelesen werden:

```sh
.venv/bin/python scripts/probe_lcd.py --port /dev/cu.DEIN_PORT --output docs/lcd-probe.json
```

Das Skript benutzt den ESP32-ROM-Bootloader und temporäre GPIO-Einstellungen, schreibt **keinen Flash und keine eFuses** und startet die installierte Anwendung danach neu. Dabei wird der laufende Betrieb unterbrochen und ein Fokus-Timer wieder Idle. Nicht gleichzeitig einen seriellen Monitor betreiben. Es ist ausschließlich für den originalen ESP32 und die hier dokumentierte E32R28T-Pinbelegung gedacht. Nur eine erkennbare Kennung zuordnen; Nullen/FF allein erlauben keine Auswahl. Unser Board antwortet erst auf den indizierten D3-Read (gewöhnliche sequentielle Reads liefern Nullen). `93 41` bestätigt ILI9341; ST7789-Kennungen werden getrennt behandelt. Das erkennt den Controller, nicht jede aufgedruckte PCB-Revisionsnummer.

Für einen wiederholbaren, strikt netzlosen Test:

```sh
.venv/bin/pio run -d firmware -e dj28-ili9341-mock -t upload --upload-port /dev/cu.DEIN_PORT
.venv/bin/python scripts/watch_device.py --port /dev/cu.DEIN_PORT --duration 90
```

Dieses Profil ignoriert WLAN-/Bridge-Konfiguration beim Start und schaltet WLAN aus. Kalibrierung, Helligkeit und UI-Präferenzen bleiben persistent. Serielle Befehle: `s` technischer Status, `h` Heap, `c` Kalibrierung, `d` Testbild/UI. Status enthält keine Credentials oder Kontowerte.

## Manueller Ablauf

1. Aufdruck prüfen: Original E32R28T → `dj28-ili9341`; E32R28T-1 → `dj28-st7789`. Ohne sichere Zuordnung kein treiberspezifisches Profil flashen; bei diesem Board ist ILI9341 bereits elektronisch bestätigt. Factory-Demo fotografieren, Flashgröße auslesen und Original sichern. Kein Full-Chip-Erase, keine eFuses.
2. Port mit `.venv/bin/pio device list` ermitteln. Flash abfragen/sichern:
   ```sh
   .venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port /dev/cu.DEIN_PORT flash_id
   mkdir -p secrets
   # Nur bei bestätigten 4 MiB:
   .venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port /dev/cu.DEIN_PORT read_flash 0 0x400000 secrets/dj28-original.bin
   ```
3. Bauen und hochladen:
   ```sh
   .venv/bin/pio run -d firmware -e dj28-ili9341
   .venv/bin/pio run -d firmware -e dj28-ili9341 -t upload --upload-port /dev/cu.DEIN_PORT
   .venv/bin/pio device monitor -p /dev/cu.DEIN_PORT -b 115200
   ```
   Bei -1 beide Befehle mit `dj28-st7789`. Standardpartition: esp32dev, 4 MiB Flash, 1.25 MiB Anwendung; vor Upload echte Flashgröße abgleichen. Upload überschreibt bestehende Anwendung.
4. Fünf Ziele nacheinander antippen und vollständig loslassen. Mitte prüft die affine Transformation (max. 25 px Fehler). Gespeichert pro Profil/Rotation 1. Bei Wiederholung Rohwerte/Orientierung kontrollieren. USB-Befehl `c` startet neu.
5. USB-Befehl `d`: RGB565-Rot/Grün/Blau, Weiß/Schwarz-Checkerboard, gelber Außenrand und Text. Erneut `d` zurück. Raw-Touch x/y/z wird nur im Testmodus ohne Secrets ausgegeben. Weißbild: Profil, Rotation, BGR und Inversion prüfen; keine 4-Zoll-Treiber verwenden.
6. Clean/Retro mit vertikalem Swipe; Codex/Fokus horizontal. Credits-/Reset-Zeile öffnet rein lesende Details. Stern oben öffnet Status/Setup. Helligkeit und Kalibrierung dort erreichbar.
7. Alle vier Ecken, je 20 horizontale und vertikale Swipes, Diagonalen und kurze Aussetzer prüfen. Je Geste höchstens eine Aktion. Lange Werte, unbekannte Zeiten und zwei-/dreistellige Resetanzahl prüfen. Alle vier Kernwerte in beiden Themes sichtbar.
8. Fokus 25/50, Start/Pause/Fortsetzen/Beenden, Seitenwechsel, Netzverlust; nach Power-Cycle Idle, Dauer erhalten. Zwei Stunden Dauerlauf; `h` protokolliert freien Heap. Fotos nur mit Mock-Daten.

## Verdrahtung

| Funktion | GPIO |
|---|---|
| LCD HSPI SCK/MOSI/MISO | 14/13/12 |
| LCD CS/DC/Reset | 15/2/EN (-1) |
| Backlight PWM, aktiv HIGH | 21 |
| Touch VSPI SCK/MOSI/MISO | 25/32/39 |
| Touch CS/IRQ | 33/36 |
| SD CS / zusätzlicher SPI CS | 5 / 27 (HIGH) |
| Audio Enable / DAC | 4 HIGH / 26 LOW |
| RGB LEDs | 22/16/17 HIGH (aus) |

Herstellerquellen: [Original inkl. Pin-Tabelle](https://www.lcdwiki.com/2.8inch_ESP32-32E_Display), [-1 Handbuch](https://www.lcdwiki.com/res/E32R28T-1/2.8inch_ESP32-32E_E32R28T-1_E32N28T-1_User_Manual.pdf). Konkrete Revision noch gegen Platine prüfen. GPIO12/15 sind Strapping-Pins, keine externen Lasten ergänzen. USB nur mit geeignetem Datenkabel; Versorgung nach Herstellerangaben.

Toptaste ist deaktiviert und nicht implementiert (T08). GPIO35 erst nach EXPAND-Prüfung, externer 2.2–10 kΩ Pull-up an 3.3 V, Schließer nach GND. Kein interner Pull-up, keine BOOT-Ersatzfunktion.

## Blinken bei der ersten Mock-Firmware

Der erste Build löschte und zeichnete das gesamte LCD jede Sekunde direkt neu. Im Nutzervideo verschwinden bei etwa 0,75 s und 1,75 s Teile der Beschriftung. Die Korrektur nutzt einen RAM-Bildpuffer und unterbindet unnötige periodische Updates statischer Seiten. USB `s` zeigt zusätzlich `DJ_RENDER` mit Frame-Zähler, Pufferstatus und maximaler Renderdauer. Für eine unveränderte Mock-Seite soll der Zähler zwischen den Abfragen gleich bleiben. Bei laufendem Fokus darf er im Sekundentakt steigen; Text und Balken sollen dabei ohne Leerbild aktualisiert werden. Sichtbare Restauffälligkeiten separat melden; ein positiver RAM-/Boot-Test ersetzt keine visuelle Bestätigung.
