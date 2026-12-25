# Installation auf dem CIC – Plan

## Warum heute noch nichts installiert wird
1. **Es gibt noch kein CIC-Programm, das nachweislich läuft.** Ob selbst gebaute Programme auf dem CIC starten,
   klärt erst der Test-Stick (Auto-Test 1). Eine Installation ohne das wäre blind.
2. **Installieren heißt beim CIC: ein HMI-Plugin wie CarPlay.** Nur so erscheint „CIC Apps“ im BMW-Menü und
   startet ohne Stick. Das Plugin ist ebenfalls selbst gebauter Code – es hängt an derselben Frage wie Punkt 1.
3. Sicherheitsregel des Projekts: zuerst Weg A (nur Stick, nichts auf dem CIC), dann Weg B (Installation).

## So installiert CarPlay (bmw-cic-mmi, nur zum Vergleich gelesen)
- Plugin-Dateien (`.so`, `.xml`, `.manifest`) nach `/mnt/EFS_RO/Hmi/data/ro/Plugins/CPL` (Ordnername genau
  3 Buchstaben), große Dateien nach `/mnt/hbdebug/cpl` (Festplatte), eigener Installations-Stick, **ein**
  CIC-Neustart, eigener Deinstallations-Stick.
- HmiMain lädt Plugins nur mit Codierung `REMOTE_HMI = aktiv` (bei dir vermutlich schon aktiv, weil CarPlay läuft).

## Geplante Stufen für CIC Apps
| Stufe | Inhalt | Voraussetzung |
|---|---|---|
| 0 (jetzt) | Stick mit Startmenü (Weg A) | Test-Stick: Programme laufen |
| 1 | Plugin `CIA` (3 Buchstaben, nicht CPL/AAP) → Eintrag „CIC Apps“ im BMW-Menü, Programm und Daten unter `/mnt/hbdebug/cicapps` | Stufe 0 im Auto gelaufen, deine Freigabe |
| 2 | Fahrzeugdaten über das Plugin (RHMI: `vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`) → Tempo für Timer, Spiele im Stand freigeben | Stufe 1 |

Pflicht für jede Installation: Speicherprüfung, Dateivergleich nach dem Kopieren, Protokoll auf dem Stick,
vorher fertiger Deinstallations-Stick, höchstens ein CIC-Neustart, kein Autostart bis zum stabilen Auto-Test,
danach nur mit Absturzsperre. HmiMain-Adressen nur nach Build-Prüfung (Fingerabdruck); unbekannter Build → nichts tun.
