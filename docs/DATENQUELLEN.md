# Fahrzeugdaten – Quellen

Alle Apps lesen über `base/vdata.h`. Heute gibt es zwei Quellen: **keine** (Weg A im Auto) und **Simulation**
(PC-Vorschau). Regel: Fahrzustand unbekannt = fährt → Spiele/Videos gesperrt.

| Möglichkeit | Weg | Liefert | Stand |
|---|---|---|---|
| RHMI-Datenmodelle (`vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`, …) | B (Plugin) | Tempo, km, Reichweite, Ort | belegt in bmw-cic-mmi (WISSEN_CIC.md 5); braucht Weg B und Freigabe |
| HmiMain-Speicher lesen (wie der Drehknopf) | A | was HmiMain kennt (z. B. Bordcomputer) | VERMUTUNG; braucht Symbolsuche im HmiMain-Abbild |
| Diagnose lesen (0x22 / KWP) über einen CIC-Dienst | A/B | Motorwerte, DPF, Fehlerspeicher | unbekannt, welcher Dienst; nur lesen |
| externe Datei `/tmp/cicapps/vdata.txt` von einem anderen Leser | A | was der Leser liefert | Idee, nicht gebaut |

Nicht erlaubt ohne Einzelfreigabe: 0x2E/0x2F/0x31 (Schreiben, Stellglieder, Routinen – z. B. xDrive-Umschalten).
Nie: 0x27, Flashen, Fehlerspeicher löschen, FSC umgehen.
