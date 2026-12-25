# cic-apps (Arbeitsname)

Eigene App-Sammlung mit App-Store für das BMW CIC HIGH (QNX 6.3.2, SH4, 1280x480, Bedienung per iDrive).
Eigenständiges Projekt – kein Fork, kein übernommener Code. CarPlay/Android Auto gehören nicht hierher.

**Stand 0.1.0:** 14 Apps + Startmenü laufen in der PC-Vorschau; Store (iPad) baut Sticks.
Im Auto **noch nicht getestet**. Für das Auto gibt es zuerst einen Machbarkeits-Test-Stick (freier Bau).

## Apps
| App | Inhalt | Hinweis |
|---|---|---|
| Cockpit | Tempo, Drehzahl, Temperaturen, Tank, Fahrt, xDrive-Seite | Daten |
| Sportanzeigen | Leistung/Drehmoment-Rundinstrumente, Ladedruck | Daten |
| Beschleunigung | 0-100, Durchzug, 1/4 Meile, Bremsweg, Bestzeiten | Daten |
| Ambiente | große Uhr, ruhige Werte | |
| Mini-Anzeige | 1–2 Werte; neben BMW-Uhr experimentell | experimentell |
| DPF | Ruß, Asche, Abgas, Regeneration | Daten, Diesel |
| Fehlerspeicher | Fehler lesen, **kein Löschen** | Diagnose nötig |
| Systeminfo | Software, REMOTE_HMI (nur gelesen), CarPlay installiert? | |
| Datenquelle | zeigt, welche Werte ankommen | Test-Hilfe |
| Tankbuch | Tankvorgänge, Verbrauch, Kosten, CSV | geht ohne Daten |
| Fahrtenbuch | Fahrten aufzeichnen, CSV | Alpha |
| Warnschlange | Spiel | nur im Stand |
| Freedoom | Retro-Shooter (doomgeneric) | nur im Stand, eigenes Programm |
| xDrive | Momentverteilung, Umschalten **gesperrt** | braucht Freigabe |

## Ordner
| Ordner | Inhalt |
|---|---|
| `base/` | Basis: Zeichnen, Schrift, UI, Eingabe, Fahrzeugdaten, Shell; `pc/` Vorschau, `cic/` CIC |
| `launcher/` | Startmenü |
| `apps/<id>/` | je App Code + `app.ini` (Version, Store-Text) |
| `store/` | Web-Store (iPad) |
| `stick/` | Startskript-Vorlage, Stick-Version |
| `tools/` | Katalog, Stick-Bau/-Prüfung, Kodierer, Vorschau, CIC-Bau, freier QNX-Bau, Freedoom |
| `tests/` | Logik- und Werkzeug-Tests |
| `docs/` | STORE, BAUEN, AUTO_CHECKLISTE, DATENQUELLEN, CODEX_PROMPT |

Katalog: `cic-repo.json` (wie `mgu-repo.json`). Schnellstart: `make test && make store`.

## Sicherheit
- Weg A: Apps laufen nur vom Stick bzw. aus `/tmp`; nichts wird installiert.
- Nie auf `/dev/fs0*` schreiben, HmiMain nie beenden, keine BMW-Dateien ändern; HmiMain wird nur gelesen.
- Spiele nur im Stand; Fahrzustand unbekannt = fährt. Kein Fehlerspeicher-Löschen, keine Steuerbefehle.
- Rückfahrkamera, PDC, Warnungen und Telefon haben Vorrang (Verhalten im Auto wird mit Test 1 geprüft).

Lizenz: noch nicht festgelegt (Freedoom-Anbindung: GPL-2.0-or-later, siehe THIRD_PARTY_NOTICES.md).
