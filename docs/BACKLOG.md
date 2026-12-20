# DeskJockey – Erweiterungen nach dem MVP

- T08: Physischer Toptaster, GPIO35 nach Pinout-Abnahme, externer Pull-up, 30 ms Entprellung. Gleicher `deskjockey::Focus`-Controller wie Touch; kein Guthabenbefehl.
- T09: Mehrere Profile. Je Profil eigener Rpc/CODEX_HOME/Provider/Cache; atomarer Wechsel mit sofort leerem Gerätecache. Der MVP verwendet genau ein lokales Profil, Label konfigurierbar.
- T10: CalendarProvider über Microsoft Graph, nur delegiertes Calendars.ReadBasic soweit ausreichend, erlaubter Consent. Kalendervertrag bereits reserviert, UI bleibt deaktiviert. Standard „Belegt“, Betreff nur Opt-in. Kein Konto/Cloud-Dienst angelegt.
- T11: Optionaler `deskjockey-agent` mit Heartbeat/Taskstatus als separater Provider, kein Abgriff von Fenstern oder Auth. Kein laufender PC für Fokus oder Bridge notwendig.
- T12: Weitere Themes, OTA, energiesparende Display-Off-/Nacht-Dimmung, Flash-/NVS-Verschlüsselung nach Entscheidung; niemals eigenständig eFuses aktivieren.
- Optional nach Grundfunktion: Display Device-Code-Setup nur nach explizitem Wunsch über verifizierte Verbindung. Kein öffentlicher Login-Endpunkt.

## Vor Live-Büroeinsatz
Freigegebene Erreichbarkeit/Hosting und Zertifikate festlegen; Heim-NAS ist nicht automatisch erreichbar. Keine Annahme eines vorhandenen Firmen-VPN. Reale Daten/Hardware einschließlich zwei Stunden Dauerlauf gemäß HARDWARE.md abnehmen.
