# cic-apps (Arbeitsname)

Eigene App-Sammlung für das BMW CIC HIGH (QNX 6.3.2, SH4, 1280x480, Bedienung per iDrive).
Eigenständiges Projekt – kein Fork, kein übernommener Code. CarPlay/Android Auto gehören nicht hierher.

Status: Fundament, noch keine App.

| Ordner | Inhalt |
|---|---|
| `base/` | Gemeinsame Basis: Bildschirm, Eingabe, Protokoll (CIC + PC-Vorschau) |
| `launcher/` | Startmenü auf dem Stick |
| `apps/` | Die Apps, je eine eigene Version |
| `stick/` | Vorlagen für Stick-Skripte |
| `tools/` | Bau-, Paket- und Prüfskripte |
| `tests/` | Logik-Tests mit normalem gcc |
| `docs/` | Entwurfsnotizen |

## Sicherheit

- Weg A: Apps laufen nur vom Stick bzw. aus `/tmp`; nichts wird installiert.
- Nie auf `/dev/fs0*` schreiben, HmiMain nie beenden, keine BMW-Dateien ändern.
- Rückfahrkamera, PDC, Warnungen und Telefon haben Vorrang.

Lizenz: noch nicht festgelegt.
