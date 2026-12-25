# CIC App-Store

**Öffentlich:** https://namelsmissing.github.io/cic-apps/ (GitHub Pages aus `docs/` auf `main`).

## Prinzip
Beim MGU lädt eine Store-App auf dem Gerät Apps aus einem Git-Katalog. Beim CIC geht das nicht (kein Internet für
eigene Programme, kein App-System). Darum: gleicher Katalog, anderer Transport.

| MGU | CIC (dieses Projekt) |
|---|---|
| Katalog `mgu-repo.json` | Katalog `cic-repo.json` (aus `apps/*/app.ini`) |
| Store-App auf der MGU installiert | **Webseite** baut im Browser einen **Stick** (ZIP); kein Server, keine Datenübertragung |
| App läuft installiert | App-Stick installiert auf die Festplatte des CIC (Apps verwalten); Start per Start-Stick, BMW-Menü-Eintrag (Plugin) folgt |

## Ablauf
1. Seite öffnen (iPad/iPhone/PC), Apps antippen (Bilder, Beschreibung, Status), auswählen.
2. **Stick erstellen** → ZIP wird im Browser gebaut (Kodierung von `copie_scr.sh`, Prüfsummen) und geladen.
3. ZIP in die Wurzel eines FAT32-Sticks entpacken, im Auto (Stand, CIC hochgefahren) ins Handschuhfach-USB.
4. Startmenü: Drehen = Auswahl, Drücken = Start, lang Drücken = zurück/Ende. Protokolle in `CICAPPS/LOG/`.

Weitere Sticks: **Start-Stick** (startet installierte Apps), **Deinstallations-Stick** (entfernt alles),
**Test-Stick** (läuft ein selbst gebautes Programm? Testbild + Systemliste), **Notfall-Stick** (Bildschirm und
Drehknopf zurück, Absturzsperre aufheben), **Analyse-Stick** (Test + Kopie des Flash-Inhalts, nur lesen – privat).
Für den Bilderrahmen lassen sich GIF-Bilder direkt auf der Seite hinzufügen; sie kommen mit in den Stick.
Details zur Installation: [INSTALLATION.md](INSTALLATION.md).

## Technik
- `docs/stickbuilder.js`: Kodierung, SHA-256, ZIP – identisch zu `tools/stick_build.py` (geprüft in `make test`).
- `docs/bin/`: CIC-Programme mit Prüfsummen (`index.json`); die Seite prüft sie vor dem Einpacken.
- `make site` erneuert Katalog, Vorschaubilder, Vorlagen und Programme in `docs/`.
- Lokal ansehen: `python3 -I tools/store_server.py` → http://127.0.0.1:8795/

## Sicherheit im Startskript
Nur `/tmp/cicapps` wird beschrieben, Kopie wird verglichen; Absturzsperre bis zum CIC-Neustart; höchstens
20 Läufe je Einstecken; Codierung nur lesen; Flash nur lesen (nur Analyse-Stick). Jeder Stick wird geprüft
(`tools/stick_check.py`): verbotene Befehle/Dateien, Kodierung, SH4-Programme, Prüfsummen.
