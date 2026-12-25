# How the store works

The store is a static web page (GitHub Pages from `docs/`). It shows the catalog `cic-repo.json` with preview
pictures and builds the USB stick entirely in the browser – no server, nothing is uploaded.

| File | Purpose |
|---|---|
| `docs/index.html`, `store.js`, `store.css` | the page |
| `docs/stickbuilder.js` | builds the stick: encodes `copie_scr.sh`, writes manifest, README and checksums, creates the ZIP |
| `docs/cic-repo.json` | catalog (generated from `apps/*/app.ini`) |
| `docs/bin/` | CIC programs with SHA-256 checksums (`index.json`); the page verifies them before packing |
| `docs/stick/` | stick script and README templates |
| `docs/previews/` | preview pictures rendered by the PC preview |

**App lock:** as long as nothing has been tested in a car, `docs/bin/index.json` contains `"apps_locked": true`. The page then
offers no app or start stick, and the app program is not published. `tools/build_store.py --release-apps` removes the lock.

`make site` regenerates catalog, pictures, templates and programs. `python3 -I tools/store_server.py` serves the
page locally at http://127.0.0.1:8795/.

Every stick produced by the command-line tools is checked by `tools/stick_check.py` (required files, FAT-safe names,
no forbidden files or commands, SH4 programs, checksums). A test makes sure the browser builder produces the same
stick content as the Python builder.
