# Fahrzeugdaten und Diagnose – Quellen

Alle Apps lesen Werte über `base/vdata.h`, Diagnose läuft über `base/vdiag.h`. Heute gibt es für beides nur
**keine Quelle** (Stick im Auto) und **Simulation** (PC-Vorschau). Regel: Fahrzustand unbekannt = fährt.

## Fahrzeugwerte
| Möglichkeit | Weg | Liefert | Stand |
|---|---|---|---|
| RHMI-Datenmodelle (`vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`, …) | Plugin | Tempo, km, Reichweite, Ort | in bmw-cic-mmi belegt; braucht Installation (INSTALLATION.md) |
| HmiMain-Speicher lesen (wie der Drehknopf) | Stick | was HmiMain kennt (Bordcomputer) | VERMUTUNG; braucht HmiMain-Abbild (Analyse-Stick) |
| Diagnose (UDS `$22`) | Stick/Plugin | Motorwerte, DPF, Raddrehzahlen | braucht Diagnoseweg (unten) |

## Diagnose (Fehlerspeicher, xDrive)
Belegt aus BMW-Diagnosebeschreibungen der F-Reihe (nur Wissen, keine Dateien im Repo):
- Fehler lesen `$19 02 0C`, löschen `$14` + 3-Byte-Code (einzeln) bzw. `$14 FF FF FF` (alle eines Steuergeräts).
- xDrive: DSC (Adresse 0x29) `LMV_FUNKTION` = DID `0xDBE1`: lesen `$22 DB E1` (1 aktiv / 0 inaktiv), setzen
  `$2E DB E1 00|01`, gilt bis zum nächsten Klemme-15-Wechsel; danach DSC-Fehler `0x480684`. Ablehnung mit
  `requestOutOfRange` = Funktion fehlt = kein xDrive.

**Offen:** wie das CIC Diagnose an andere Steuergeräte schickt. Im Netz der F-Reihe hängt das CIC am
Zentralgateway; ein Diagnoseweg aus HmiMain heraus ist nicht dokumentiert. Nächster Schritt: Analyse-Stick
(Systemliste + HmiMain-Abbild) und Auswertung am PC. Bis dahin zeigen Fehlerspeicher und xDrive
„Kein Diagnosezugang“.
