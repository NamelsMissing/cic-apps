# Installation auf dem CIC

## Was der App-Stick kann (ab Stick 0.3.0)
Im Startmenü gibt es **Apps verwalten**. Dort steht je App die Version auf dem Stick und auf dem CIC:
„nicht installiert“, „installiert 0.1.0“, „Update 0.1.0 → 0.2.0“, „installiert (neuer als Stick)“.
Drücken wählt *Installieren*, *Aktualisieren* oder *Deinstallieren*; „Alle installieren / aktualisieren“ markiert
alles Neue. „Ausführen“ → Rückfrage → das Stick-Skript arbeitet den Auftrag ab und zeigt danach das Ergebnis.

## Wo installiert wird
Ausschließlich in einen eigenen Ordner auf der **Festplatte** des CIC – nichts im Flash, keine BMW-Datei:

```
/mnt/hbdebug/cicapps/
  bin/cicapps        Programm: Startmenü + Code aller eingebauten Apps
  bin/doom           nur wenn Doom installiert ist (eigenes Programm)
  doom/*.wad         Spieldaten (eigene DOOM.WAD oder Freedoom)
  INSTALLED.TXT      core=<Version>, app=<id>|<Version> – welche Apps installiert sind
  data/              Daten und Einstellungen (Tankbuch, Fahrten, Service, Rekorde …)
```

- Beim ersten Installieren werden die Daten vom Stick (`CICAPPS/data`) übernommen.
- **Updates behalten die Daten.** Eine einzelne App deinstallieren lässt ihre Daten liegen (Neuinstallation findet
  sie wieder). „Alles deinstallieren“ bzw. der Deinstallations-Stick entfernt den ganzen Ordner.
- Jede Kopie wird verglichen (`cmp`), der freie Platz wird vorher geprüft, das Programm wird erst als `.new`
  kopiert und dann umbenannt (alte Fassung bleibt bis dahin erhalten). Protokoll: `CICAPPS/LOG/START.TXT`.

## Können alle Apps konfliktfrei parallel installiert sein?
Ja:
- **Ein Programm, ein Ordner:** Alle eingebauten Apps stecken im selben Programm und laufen nie gleichzeitig –
  das Startmenü öffnet immer genau eine. Sie teilen sich keinen Speicher und keine Bildschirmebene.
- **Eigene Dateien je App** in `data/` (Dateinamen beginnen mit der App-Kennung) – keine App überschreibt eine andere.
- **Neben CarPlay/Android Auto (bmw-cic-mmi):** eigener Ordner (`cicapps`, nicht `cpl`/`aap`), keine
  Plugin-Dateien, eigene Ebenen-Nummer (301/302). Der Drehknopf wird nur stummgeschaltet, solange CIC Apps offen
  ist, und danach zurückgegeben.
- **Doom** ist ein eigenes Programm, startet erst, wenn das Menü beendet ist, und gibt danach zurück.
- Geprüft im Ablauftest `tests/test_installer.py` (u. a.: fremder Ordner `/mnt/hbdebug/cpl` bleibt unberührt).

## Start nach der Installation
Ohne Plugin startet das CIC eigene Programme nur über einen Stick. Nach der Installation genügt der kleine
**Start-Stick** (nur `copie_scr.sh`, kein Programm): er startet `/mnt/hbdebug/cicapps/bin/cicapps` direkt von der
Festplatte, Daten bleiben auf dem CIC.

**Ohne Stick, mit Eintrag im BMW-Menü** (wie CarPlay) braucht es zusätzlich ein HMI-Plugin
(`/mnt/EFS_RO/Hmi/data/ro/Plugins/<3 Buchstaben>`, Codierung `REMOTE_HMI = aktiv`). Das ist die nächste Stufe –
erst wenn feststeht, dass selbst gebaute Programme auf dem CIC laufen (Test-Stick) und nach deiner Freigabe.
Kein Autostart vor einem stabilen Auto-Test, danach nur mit Absturzsperre.

## Sticks im Überblick
| Stick | Inhalt | Wirkung |
|---|---|---|
| App-Stick | Programm + gewählte Apps | Startmenü, Apps verwalten (installieren/aktualisieren/deinstallieren) |
| Start-Stick | nur Startskript | startet die installierten Apps |
| Deinstallations-Stick | Startskript (+ Programm für die Rückgabe) | entfernt `/mnt/hbdebug/cicapps` komplett |
| Notfall-Stick | Programm | Bildschirm und Drehknopf zurück an das BMW-Menü, Absturzsperre weg |
| Test-/Analyse-Stick | Testprogramm | Machbarkeit (Testbild), Systemliste, optional Flash-Kopie (nur lesen) |
