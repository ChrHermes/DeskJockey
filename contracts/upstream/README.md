# Codex 0.179.0 – generiertes Referenzschema

Unverändert generiert mit projektlokalem `tools/node_modules/.bin/codex app-server generate-json-schema --out contracts/upstream` (codex-cli 0.179.0). `tools/package-lock.json` fixiert Paket und Integrität. Diese Dateien sind Referenz/Validierung, keine API der Firmware.

Verifiziert: `rateLimitResetCredits`, availableCount, credits; Status `available/redeeming/redeemed/unknown`, resetType `codexRateLimits/unknown`. Nur available + codexRateLimits wird als Detail angezeigt. Die maßgebliche Anzahl bleibt erhalten. expiresAt=null bleibt gemäß DeskJockey-Spezifikation unbekannt, auch wenn dieses Upstream-Schema null als nicht verfallend beschreibt.

Keine Einlöse-/Thread-/Turn-Methoden im Adapter freigegeben. Bei Versionswechsel Schema explizit neu generieren, Mapping und Tests prüfen. Keine automatische Aktualisierung auf main.
