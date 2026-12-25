# CIC Apps

Eigene Apps für das BMW **CIC HIGH** (CIC Professional, 1280×480, Bedienung per iDrive) – mit öffentlichem
App-Store, der den USB-Stick direkt im Browser baut, und Installation auf das CIC.

**👉 App-Store / Stick-Ersteller: https://namelsmissing.github.io/cic-apps/**

> Unabhängiges Hobbyprojekt, keine Verbindung zu BMW. **Beta – im Auto noch nicht getestet.** Nutzung auf eigene
> Gefahr. Nicht für CCC, NBT, NBT EVO oder das kleine CIC. [English](README.en.md)

## Stand (Stick 0.3.0)
- 22 Apps + Startmenü + „Apps verwalten“ laufen in der PC-Vorschau (alle Bilder im Store sind echte Vorschau-Bilder).
- Installieren, Aktualisieren, Deinstallieren auf die Festplatte des CIC – Ablauf auf dem Pi getestet.
- Test-Stick fertig: prüft im Auto, ob selbst gebaute Programme laufen. Der App-Stick fürs Auto folgt danach.
- Fahrzeugdaten und Diagnose brauchen noch einen belegten Zugang vom CIC. Bis dahin: Tests ohne Tempo mit
  Stand-Bestätigung.

## Apps
| App | Inhalt |
|---|---|
| Cockpit | Tempo, Drehzahl, Temperaturen, Tank, Fahrt, xDrive-Seite |
| Sportanzeigen | Leistung/Drehmoment-Rundinstrumente, Ladedruck |
| Beschleunigung | 0-100, Durchzug, 1/8 und 1/4 Meile, Bremsweg, Bestzeiten |
| Schaltblitz | Drehzahl-Lichtleiste, blinkt ab Schaltdrehzahl |
| G-Kraft | Längs-/Querbeschleunigung im Kreis, Höchstwerte |
| Leistungsmessung | Leistung und Drehmoment geschätzt, mit Kurve |
| Ambiente | große Uhr, ruhige Werte |
| Mini-Anzeige | 1–2 Werte groß; neben der BMW-Uhr experimentell |
| Warmlauf | Öl/Kühlmittel nach dem Start, Prognose, Drehzahltipp |
| DPF | Ruß, Asche, Abgas, Regeneration (Diesel) |
| Fehlerspeicher | Fehler lesen und löschen: einzeln, je Steuergerät oder alle |
| Service | eigenes Serviceheft mit Fälligkeiten |
| Eco-Trainer | Wertung der Fahrweise mit Tipp |
| Systeminfo | Software, Codierung (nur gelesen), CarPlay installiert? |
| Datenquelle | zeigt, welche Fahrzeugwerte ankommen |
| Tankbuch | Tankvorgänge, Verbrauch, Kosten, CSV |
| Fahrtenbuch | Fahrten aufzeichnen, CSV |
| Bilderrahmen | eigene GIF-Bilder (auch animiert) |
| Warnschlange | Spiel, nur im Stand |
| Blöcke | fallende Steine, nur im Stand |
| Doom | Doom mit eigener WAD oder Freedoom (doomgeneric), nur im Stand – CIC-Programm folgt |
| xDrive | erkennt xDrive, Hinterradantrieb bis Zündung aus |

Ideen teils aus MGU-Projekten (mgu-apps, idrive7-apps); der Code ist eigenständig.

## So funktioniert es
1. Store öffnen, Apps wählen, **Stick erstellen** – das ZIP entsteht im Browser.
2. Inhalt in die Wurzel eines FAT32-Sticks, Auto im Stand, Stick ins Handschuhfach-USB.
3. Das CIC startet `copie_scr.sh`: Startmenü auf eigener Bildschirmebene. Drehen = Auswahl, Drücken = Start,
   lang Drücken = zurück. **Apps verwalten** installiert/aktualisiert/deinstalliert nach `/mnt/hbdebug/cicapps`.
4. Danach genügt der kleine **Start-Stick**. Der **Deinstallations-Stick** entfernt alles wieder.

Mehr: [Store](docs/STORE.md) · [Installation](docs/INSTALLATION.md) · [Bauen / wozu QNX](docs/BAUEN.md) ·
[Auto-Test](docs/AUTO_CHECKLISTE.md) · [Daten & Diagnose](docs/DATENQUELLEN.md)

## Sicherheit
- Nichts wird in den Flash geschrieben, HmiMain wird nie beendet, keine BMW-Dateien werden geändert. Installiert
  wird nur in den eigenen Ordner `/mnt/hbdebug/cicapps` (Festplatte), mit Vergleich nach jeder Kopie.
- Vom HmiMain-Speicher wird gelesen; geschrieben wird nur ein Wert, damit das BMW-Menü den Drehknopf ignoriert,
  solange CIC Apps offen ist – auf jedem Weg zurückgesetzt (Notfall-Stick, spätestens CIC-Neustart).
- Fehler löschen und xDrive aus nur im Stand, mit Rückfrage; Fehlerliste wird vorher gesichert.
- Spiele nur im Stand. Ist das Tempo unbekannt, fragt die App „Steht das Fahrzeug?“ – nur bestätigen, wenn es steht.

## Entwicklung
```
make test      # Logik-, Werkzeug-, Installer- und Webseiten-Tests, Regelprüfung
make sh4check  # alle CIC-Quellen für SH4 übersetzen (ohne Gleitkomma)
make site      # Vorschaubilder + Store-Seite in docs/
```
Aufbau: `base/` (Grafik, Schrift, UI, Eingabe, Daten, Diagnose, Installation, GIF, CIC-/PC-Unterbau) ·
`launcher/` (Startmenü, Apps verwalten) · `apps/<id>/` (Code + `app.ini`) · `docs/` (Store-Seite + Doku) ·
`stick/` · `tools/` · `tests/`. Katalog: `cic-repo.json`.

## Lizenz
Noch nicht festgelegt (alle Rechte vorbehalten, bis eine Lizenz ergänzt ist). `apps/doom/port/` ist
GPL-2.0-or-later. Drittanbieter: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Kein Code aus bmw-cic-mmi
oder den MGU-Projekten übernommen, nur Erkenntnisse und Ideen.
