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
Goal: does a self-built program run, does its display layer appear, what does the reversing camera do?
1. Store page → *More sticks* → **Test stick**; extract the ZIP to a FAT32 stick.
2. Plug it in and **do not use the controller** (the BMW menu behind would react).
3. Expected after a few seconds: status screen “CIC-Test” / “CIC test” with every step (analysis stick: MB counter while
   copying), then the test image with colour bars, “CIC Apps – Testbild”, German umlauts and a countdown
   from 15 to 1. Then the result
   stays on the screen until you pull the stick (at most 60 s) and the BMW menu returns.
4. After the test image the **data test** shows live values for 90 seconds (engine running, parked, handbrake on). One by one:
   rev to about 2000, lights on/off, open and close the driver's door, then foot on the brake and briefly **R**, back to P.
   In R the screen must switch to the reversing camera and return in P. Compare speed, rpm, temperatures, fuel and range with
   the instrument cluster.
5. If there is no picture and the BMW menu stays: the program did not start – the logs show why.
6. Keep: `CICAPPS/LOG/COMPAT.TXT` (compatibility result), `START.TXT`, `HALLO.TXT`, `BILD.TXT`, `DATEN.TXT` (vehicle values incl. mileage), `SYSTEM.TXT`.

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
