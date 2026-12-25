# apps

Je App ein Ordner mit `app.ini` (id, name, version, stage, needs, parked, external, desc) und C-Code mit
`const app_def g_app_<id>`. Neue App: Ordner anlegen, in `apps/applist.c` und `tools/cic_lib.py` (ORDER) eintragen,
`python3 tools/catalog.py`. Version in `app.ini` und `#define …_VERSION` gleich halten (prüft `make test`).
Logik ohne Bildschirm in eigene Dateien (z. B. `timer/perf.c`, `tanken/fuel.c`) – die werden in `tests/` geprüft.
