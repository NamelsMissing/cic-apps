# Car test checklist

**Results so far**
| Date | Stick | Result |
|---|---|---|
| 2026-12-26 | analysis stick 0.7.0 | The CIC ran the stick script. It stopped at the first step because `/tmp` on the CIC cannot hold folders; the test program was not started yet. Fixed in 0.7.1. |
| 2026-12-26 | analysis stick 0.7.1 | F11, CIC High, QNX 6.3.2: program runs, screen 1280×480, own layer shown, BMW software and controller recognised (`result=ok`), flash copy 128 MB in 210 s. The final message did not close by itself in time and was ended by the script; fixed in 0.7.2. |

All tests: car parked (P, handbrake), ignition on or engine running, CIC fully started, glovebox USB port.
Afterwards keep the folder `CICAPPS/LOG/` from the stick (it contains no VIN, except the analysis stick's flash copy).
Abort at any time by pulling the stick. If the picture stays: emergency stick; otherwise restart the CIC (at most once
per test).

## Test 1 – test stick
**0.8.0:** two recordings completed. The camera appeared, but the live data screen did not return after P.
The final status was a new screen. Do not repeat this test to validate the new code.

**0.9.0 source, pending build and vehicle validation:** check the ZIP version before testing.
1. Prepare a clean FAT32 **test** stick, not an analysis or app stick. Keep an emergency stick ready.
2. With the car parked and the CIC fully started, insert the stick. Do not use the controller or drive.
3. The status, colour bars and live display are optional. If BMW has priority or the status is uncertain, the
   test continues without the display. This is intentional and is not proof of a launch failure.
4. While stationary, switch lights on/off and open/close the driver's door. No gear change is required.
   Do not try to force BMW's screen away. The recording phase lasts 90 seconds, excluding checks and the test image.
5. The final status can be suppressed. With no final message use a stick with an activity light and allow
   ample time for the test and writes to finish. A blank screen alone does not mean it is safe to remove the stick.
6. Keep `START.TXT`, `COMPAT.TXT`, `DATEN.TXT`, `BILD.TXT` and `STDOUT.TXT` private.
   A data exit code of 7 means the run ended without reclaiming the display. Check `daten Ende` and `Test Ende`.
   Always distinguish camera visibility, layer release and actual live resumption; continued recording is not resumption.

## Test 1b – analysis stick (optional)
Like test 1, plus a read-only copy of the flash memory as `CICAPPS/LOG/fs0.img` (takes a few minutes, keep the
engine running). The file contains private vehicle data – keep it private.

## Test 2 – app stick (when available)
1. Store page → select apps → **Build stick**.
2. Expected: status screen (check, installed apps, backup), then the launcher “CIC Apps” with tiles. Turn moves, press opens, press and hold (0.8 s) goes back. The BMW
   menu behind must **not** react while CIC Apps is open.
3. Check: Live Data shows “keine” (none), System Info shows REMOTE_HMI and CarPlay, Fuel Log saves an entry, games ask
   “Steht das Fahrzeug?”, Fault Codes and xDrive show “Kein Diagnosezugang”.
4. Close with *Schließen* → BMW menu returns and the controller works normally again.

## Test 2b – Phone Terminal
Needs a passed test 2, an ENET cable (OBD) and a laptop.
1. Connect the ENET cable, ignition on, then plug in the app stick and open **Phone Terminal** → *Steht - starten*.
2. Expected: QR code and an address such as `169.254.x.x:8480`. “Kein Netzwerk” (no network) is a valid result too.
3. On the laptop scan the QR code or let someone read it with a phone and type the full address including the part
   after `#`. The page “CIC Terminal” opens. Tap *System*, then *Netzwerk*.
4. Tap *Trennen*. Expected on the CIC: “Getrennt”.
5. Keep `CICAPPS/LOG/CICAPPS.TXT`.

## Test 3 – install
1. App stick → *Verwalten* (Manage): all apps “nicht installiert”, header “CIC nichts installiert”.
2. *Alle installieren / aktualisieren* → *Ausführen* → *Ja*. Expected: “n erledigt, 0 Fehler”.
3. Close, pull the stick, plug in the **start stick**: launcher appears with the installed apps and your data.
4. Optional: uninstall one app and check that it disappears from the launcher.
5. Finally the **uninstall stick**: afterwards the start stick starts nothing.
6. Keep `CICAPPS/LOG/START.TXT` (job, verification, free space).
