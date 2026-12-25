# CIC App-Store

## Warum kein Store *auf* dem CIC
Beim MGU gibt es eine Store-App auf dem Gerät, die Apps aus einem Git-Katalog lädt. Beim CIC geht das nicht:
kein Internetzugang für eigene Programme, kein App-Framework, keine Installation ohne Plugin-Eingriff (Weg B).
Darum ist der Store hier **zweigeteilt** – gleiches Prinzip, anderer Transport:

| MGU | CIC (dieses Projekt) |
|---|---|
| Katalog `mgu-repo.json` | Katalog `cic-repo.json` (aus `apps/*/app.ini`) |
| Store-App auf der MGU lädt und installiert | **Web-Store** auf dem Pi (iPad/iPhone) stellt einen **Stick** zusammen |
| App läuft installiert | App läuft **vom Stick** über das Startmenü (Weg A, nichts installiert) |

## Ablauf
1. iPad: Store öffnen (`http://100.65.28.85:8795/` über Tailscale).
2. Apps antippen (Bilder, Beschreibung, ehrlicher Status) und auswählen.
3. **Stick erstellen** → ZIP. In „Dateien“ entpacken, Inhalt in die Wurzel eines FAT32-Sticks.
4. Auto: Stand, CIC hochgefahren, Stick ins Handschuhfach-USB. `copie_scr.sh` startet das Startmenü.
5. Startmenü: Drehen = Auswahl, Drücken = Start, lang Drücken = zurück/Ende. Logs in `CICAPPS/LOG/`.

Zusätzlich: **Test-Stick** (Machbarkeit: läuft ein selbst gebautes Programm, erscheint das Testbild?) und
**Notfall-Stick** (Bildschirm an das BMW-Menü zurück, Absturzsperre aufheben).

## Stick-Inhalt
```
copie_scr.sh              kodiertes Startskript (tools/cicenc.py, Vorlage stick/copie_scr.tmpl.sh)
CICAPPS/bin/cicapps       ein Programm: Startmenü + alle eingebauten Apps
CICAPPS/bin/freedoom      nur wenn gewählt und gebaut (eigenes Programm)
CICAPPS/MANIFEST.TXT      gewählte Apps mit Version  -> das Startmenü zeigt nur diese
CICAPPS/SHA256.TXT        Prüfsummen aller Dateien
CICAPPS/LIESMICH.TXT      Kurzanleitung
CICAPPS/data/             App-Daten (Tankbuch, Fahrten, Rekorde, Einstellungen)
CICAPPS/LOG/              Protokolle (START.TXT, CICAPPS.TXT, ...)
```
Jeder Stick wird vor der Ausgabe geprüft (`tools/stick_check.py`): Pflichtdateien, FAT-taugliche Namen, keine
verbotenen Dateien, Skript dekodiert sauber und enthält keine verbotenen Befehle (Flash, HmiMain beenden,
Codieren, Schreiben in BMW-Bereiche, Neustart), Programme sind SH4-ELF, Prüfsummen stimmen.

## Sicherheit im Skript
- Nur `/tmp/cicapps` wird beschrieben (Kopie des Programms), Vergleich nach dem Kopieren.
- Absturzsperre: nach unnormalem Ende bleibt `/tmp/cicapps/lock` bis zum CIC-Neustart → kein Neustart-Kreislauf.
- Schleifenschutz: höchstens 20 Läufe je Stick-Einstecken.
- Codierung nur lesen (`codingtool get gHMI fREMOTE_HMI`).

## Server starten (bmwdev, Pi)
```
cd /mnt/bmw-data/Projekte/CIC-Arbeit/repos/cic-apps && make store && python3 -I tools/store_server.py --host 127.0.0.1 --host 100.65.28.85
```
Port 8795. Nur localhost und Tailscale, nicht das Heimnetz.
