# apps

One folder per app with `app.ini` (id, name, version, stage, needs, parked, external, summary, desc) and C code
defining `const app_def g_app_<id>`. Icons are in `icons.c`. To add an app: create the folder, add it to
`apps/applist.c` and to `ORDER` in `tools/cic_lib.py`, run `python3 tools/catalog.py`. Keep the version in `app.ini`
and `#define …_VERSION` identical (checked by `make test`). Logic without screen code goes into separate files
(e.g. `logic.c`, `timer/perf.c`, `tanken/fuel.c`) so it can be tested in `tests/`.
