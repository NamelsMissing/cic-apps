# CIC Apps

Eigene Apps für das BMW **CIC HIGH** (CIC Professional, 1280×480, Bedienung per iDrive) – mit öffentlichem
App-Store, der den USB-Stick direkt im Browser baut.

**👉 App-Store / Stick-Ersteller: https://namelsmissing.github.io/cic-apps/**

> Unabhängiges Hobbyprojekt, keine Verbindung zu BMW. **Beta – im Auto noch nicht getestet.** Nutzung auf eigene
> Gefahr. Nicht für CCC, NBT, NBT EVO oder das kleine CIC. [English](README.en.md)

## Stand (Version 0.2.0)
- 14 Apps + Startmenü laufen in der PC-Vorschau (alle Bilder im Store sind echte Vorschau-Bilder).
- Test-Stick fertig: prüft im Auto, ob selbst gebaute Programme laufen (freier Bau ohne QNX-SDK).
- App-Stick fürs Auto folgt nach dem Test. Fahrzeugdaten und Diagnose brauchen noch einen belegten Zugang vom CIC.

## Apps
| App | Inhalt |
|---|---|
| Cockpit | Tempo, Drehzahl, Temperaturen, Tank, Fahrt, xDrive-Seite |
| Sportanzeigen | Leistung/Drehmoment-Rundinstrumente, Ladedruck |
| Beschleunigung | 0-100, Durchzug, 1/8 und 1/4 Meile, Bremsweg, Bestzeiten |
| Ambiente | große Uhr, ruhige Werte |
| Mini-Anzeige | 1–2 Werte groß; neben der BMW-Uhr experimentell |
| DPF | Ruß, Asche, Abgas, Regeneration (Diesel) |
| Fehlerspeicher | Fehler lesen und löschen: einzeln, je Steuergerät oder alle |
| Systeminfo | Software, Codierung (nur gelesen), CarPlay installiert? |
| Datenquelle | zeigt, welche Fahrzeugwerte ankommen |
| Tankbuch | Tankvorgänge, Verbrauch, Kosten, CSV |
| Fahrtenbuch | Fahrten aufzeichnen, CSV |
| Warnschlange | Spiel, nur im Stand |
| Freedoom | Retro-Shooter (doomgeneric), nur im Stand – noch nicht im Stick |
| xDrive | erkennt xDrive, Hinterradantrieb bis Zündung aus |

## So funktioniert es
1. Store öffnen, Apps wählen, **Stick erstellen** – das ZIP entsteht im Browser.
2. Inhalt in die Wurzel eines FAT32-Sticks, Auto im Stand, Stick ins Handschuhfach-USB.
3. Das CIC startet `copie_scr.sh` vom Stick: Startmenü auf eigener Bildschirmebene, nichts wird installiert.
   Drehen = Auswahl, Drücken = Start, lang Drücken = zurück. 2 Minuten ohne Eingabe → zurück ins BMW-Menü.

Mehr: [Store](docs/STORE.md) · [Installation (Plan)](docs/INSTALLATION.md) · [Bauen](docs/BAUEN.md) ·
[Auto-Test](docs/AUTO_CHECKLISTE.md) · [Daten & Diagnose](docs/DATENQUELLEN.md)

## Sicherheit
- Nichts wird in den Flash geschrieben, HmiMain wird nie beendet, keine BMW-Dateien werden geändert.
- Vom HmiMain-Speicher wird gelesen; geschrieben wird nur ein Wert, damit das BMW-Menü den Drehknopf ignoriert,
  solange CIC Apps offen ist – auf jedem Weg zurückgesetzt (Notfall-Stick, spätestens CIC-Neustart).
- Fehler löschen und xDrive aus nur im Stand, mit Rückfrage; Fehlerliste wird vorher auf dem Stick gesichert.
- Spiele nur im Stand; Fahrzustand unbekannt = fährt. Rückfahrkamera/PDC/Telefon haben Vorrang.

## Entwicklung
```
make test      # Logik-, Werkzeug- und Webseiten-Tests, Regelprüfung
make sh4check  # alle CIC-Quellen für SH4 übersetzen (ohne Gleitkomma)
make site      # Vorschaubilder + Store-Seite in docs/
```
Aufbau: `base/` (Grafik, Schrift, UI, Eingabe, Daten, Diagnose, CIC-/PC-Unterbau) · `launcher/` · `apps/<id>/`
(Code + `app.ini`) · `docs/` (Store-Seite + Doku) · `stick/` · `tools/` · `tests/`. Katalog: `cic-repo.json`.

## Lizenz
Noch nicht festgelegt (alle Rechte vorbehalten, bis eine Lizenz ergänzt ist). `apps/freedoom/port/` ist
GPL-2.0-or-later. Drittanbieter: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Kein Code aus bmw-cic-mmi
übernommen, nur Erkenntnisse.
