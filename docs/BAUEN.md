# Bauen

## Auf dem Pi (alles ohne QNX)
| Befehl | Ergebnis |
|---|---|
| `make` | `out/pc/cicsim` – PC-Vorschau (simulierte Zeit, Skript-Eingaben, Bilder 1280x480) |
| `make test` | Logik-Tests (gcc), Werkzeug-Tests (Python), Regelprüfung |
| `make sh4check` | jede CIC-Quelle mit freiem SH4-GCC übersetzt, Prüfung auf Gleitkomma-Rechnung |
| `make site` | Vorschaubilder + Store-Seite `docs/` (GitHub Pages) |
| `python3 -I tools/qnxfree/build_probe.py` | **freier QNX-Bau** des Testprogramms `probe` |
| `sh tools/freedoom/fetch.sh && sh tools/freedoom/build_pc.sh` | Freedoom-PC-Vorschau (echte Engine) |

SH4-GCC: Debian-Pakete `gcc-sh4-linux-gnu` u. a., ohne sudo per `apt-get download` + `dpkg -x` entpackt nach
`/mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/root` (nicht im Repo).

## CIC-Programme: zwei Wege
### A – QNX Momentics 6.3.0 SP3 (bewährt, proprietär)
`QNX_HOST=… QNX_TARGET=… python3 tools/build_cic.py` → `cicapps`, `probe`, `build-info.json`.
Läuft nur auf x86 (Windows/Linux). Das SDK liegt **nicht** unter `/mnt/bmw-data` und darf nicht ins Repo.

### B – frei: Debian-GCC + eigener Startcode (Machbarkeit, VERMUTUNG bis Auto-Test)
`tools/qnxfree/`: eigener `_start` (Aufrufkonvention aus der Struktur eines vorhandenen QNX-SH4-Programms
gelesen, siehe WISSEN_CIC.md), Ersatzbibliotheken nur mit Symbolnamen, Lader `/usr/lib/ldqnx.so.2`,
SysV-Hash, Ladeadresse `0x08040000`, keine GNU-Programmköpfe. Ergebnis hat die Struktur eines QNX-Programms.
- **Stufe 1** (fertig): `probe hallo` (stdout), `probe bild` (Testbild über libgf/Layer-Manager), `probe restore`.
- **Stufe 2** (offen): `cicapps` frei bauen. Braucht QNX-Werte, die nicht geraten werden dürfen:
  `open`-Flags, `struct dirent`, `devctl`-Codes und `procfs_mapinfo` für das Drehknopf-Lesen.
  Möglich mit den Headern aus einem SDK oder nach Belegen aus Auto-Protokollen.

## Stick
`python3 -I tools/stick_build.py --bin DIR --out X.zip [--apps …] [--probe|--notfall]` und
`python3 -I tools/stick_check.py X.zip`. Ablage: `CIC-Arbeit/build-out/sticks/`.

## Wozu QNX?
QNX ist das **Betriebssystem des CIC** (Version 6.3.2). Ein Programm muss genau dafür übersetzt sein: richtiger
Prozessor (SH4), richtiger Programmlader (`ldqnx.so.2`), richtige Bibliotheken und – entscheidend – die
**QNX-eigenen Werte** (Dateiflags, Aufbau von Systemstrukturen, Codes zum Lesen des HmiMain-Speichers).
Das offizielle Paket „QNX Momentics 6.3.0 SP3“ liefert all das fertig. Es ist kein Muss:

| Teil | mit QNX Momentics | freier Weg (dieses Repo) |
|---|---|---|
| Compiler | ntosh-gcc 3.3.5 | Debian gcc-sh4-linux-gnu 14 (fertig) |
| Programmstart, Lader | Startcode des SDK | eigener Startcode `tools/qnxfree/start.S` (fertig) |
| Bibliotheken zum Linken | SDK | Ersatzbibliotheken nur mit Namen (fertig) |
| QNX-Werte (Header) | SDK | **offen** – belegen aus öffentlichen QNX-Quellen (openqnx) und/oder dem Analyse-Stick |

## Was zum Bauen fehlt
- **Testprogramm `probe`:** nichts – fertig (freier Bau). Ob es auf dem CIC läuft: Test-Stick.
- **App-Programm `cicapps`:** QNX-Werte für Dateien, Ordner, `/proc` und Threads belegen (siehe oben), dann
  freier Bau wie `probe`. Mit QNX Momentics: `tools/build_cic.py` (fertig vorbereitet).
- **Doom fürs CIC:** wie `cicapps`, dazu Drehknopf-Steuerung und schnelle Bildausgabe (direkter Bildspeicher statt
  Rechtecke). Die PC-Vorschau läuft schon mit der echten Engine.
- **Plugin (Eintrag im BMW-Menü):** zusätzlich die C++-Plugin-Schnittstelle von HmiMain (Wissen aus bmw-cic-mmi)
  und ein passender C++-Bau (VERMUTUNG: gcc 14 mit gcc-3.3-kompatibler Einstellung).
