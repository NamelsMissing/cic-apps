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

## Was zum Bauen fehlt
- **Testprogramm `probe`:** nichts – fertig (freier Bau).
- **App-Programm `cicapps`:** entweder QNX Momentics 6.3.0 SP3 (proprietär, nicht vorhanden) **oder** freier Bau
  Stufe 2; dafür nötig: erfolgreicher Auto-Test 1 und belegte QNX-Werte (open-Flags, `dirent`, `devctl`/`procfs`),
  z. B. aus dem Analyse-Stick (QNX-`libc` und Programme im Flash-Abbild).
- **Plugin (Installation):** zusätzlich die C++-Schnittstelle des HmiMain-Plugins (Wissen aus bmw-cic-mmi) und
  ein C++-Bau, der zu gcc 3.3.5 passt (VERMUTUNG: gcc 14 mit passender ABI-Einstellung).
