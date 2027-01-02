# CIC Apps

Custom apps for the BMW **CIC Professional** head unit (CIC HIGH, 1280×480, iDrive controller) – with a web app
store that builds the USB stick in your browser. The goal is to install the apps on the CIC.

> [!CAUTION]
> **Do not install anything yet. The apps have not been tested in a car.**
> In the first car test (F11, CIC High, 2026-12-26) our test program started, showed its picture and recognised the CIC. The app
> menu, installing, updating and uninstalling are still untested in a car, and it is not known whether they cause problems.
> App downloads are therefore **locked** in the store. Do not build and install app sticks from the source code either.
> Only the test, analysis, emergency and uninstall sticks can be downloaded. Only the analysis stick has been
> tested in one car so far – use them at your own risk, parked only. The test and analysis sticks install nothing on the CIC.

**👉 App store and stick builder: https://namelsmissing.github.io/cic-apps/**

> Independent hobby project, not affiliated with BMW. Use at your own risk.
> Not for CCC, NBT, NBT EVO or the small-screen CIC.

## Status
- 23 apps, a launcher and an app manager run in the PC preview; the store pictures are real screenshots of it.
- Install, update and uninstall on the CIC are implemented and tested on a PC.
- The **test stick** is available: it checks whether your CIC runs self-built programs. The app stick
  stays **locked** until this is confirmed and the apps have been tested in a car.
- Vehicle data (speed, rpm, temperatures, torque, fuel …) is read from the BMW interface – read-only and not yet
  confirmed in a car. Diagnostics (fault codes, xDrive) are not available yet.
- The in-car menus are available in **English and German** – choose the car language when you build the stick.

## Apps
| App | What it does |
|---|---|
| Cockpit | Speed, RPM, temperatures, fuel, trip and torque split on one screen |
| Gauges | Power and torque dials with boost and temperatures |
| Drag Timer | 0–100 km/h, roll-on, 1/8 and 1/4 mile, braking distance, best times |
| Shift Light | RPM light bar that flashes at your shift point |
| G-Meter | Longitudinal and lateral g-forces with peak values |
| Dyno | Estimated power and torque with curve |
| Ambient | Calm dark screen with a large clock |
| Mini View | One or two values of your choice, shown large |
| Warm-Up | Oil and coolant temperature after a cold start, estimate and RPM tip |
| DPF Monitor | Diesel particulate filter: soot, ash, regeneration |
| Fault Codes | Read and clear fault codes: one, per module or all (parked only) |
| Service Log | Your own service book with due dates |
| Eco Coach | Scores your driving style and gives a tip |
| System Info | CIC software, coding (read-only), CarPlay status |
| Live Data | Shows which vehicle values are coming in |
| Fuel Log | Refuels, consumption, cost per 100 km, CSV export |
| Trip Log | Records trips, CSV export |
| Photos | Your own GIF pictures, also animated |
| Snake | Classic snake game (parked only) |
| Blocks | Falling blocks game (parked only) |
| Doom | The classic shooter (parked only) – coming later |
| xDrive | Detects xDrive and switches to rear-wheel drive until ignition off (parked only) |
| Phone Terminal | Command line for the CIC in your phone's browser, paired by QR code (parked only, early version) |

Phone Terminal uses the CIC's own network, reached through an ENET cable. It does not support Wi-Fi yet. Details:
[docs/PHONE_TERMINAL.md](docs/PHONE_TERMINAL.md).

Fault Codes and xDrive need a diagnostic connection from the CIC to the other control modules, which is not
available yet.

## Installation guide

> [!WARNING]
> **Installing apps is not possible at the moment** – the app and start sticks are locked because nothing has been
> tested in a car. Steps 1 and 2 also apply to the test and analysis sticks. Steps 3 to 5 describe how the apps are meant
> to work later. The test steps are in the [car test checklist](docs/TESTING.md).

### 1. What you need
- A BMW with **CIC Professional** (8.8″ screen, 1280×480).
- A USB stick, 4–32 GB, formatted as **FAT32** with an **MBR** partition table.
- The USB port in the **glovebox** (the armrest port does not start scripts).

### 2. Build and prepare the stick
1. Open the [store](https://namelsmissing.github.io/cic-apps/), choose the **car language** (English or German) at the bottom and
   tap **Test stick** or **Analysis stick**. *(Later, once unlocked: select apps and tap **Build stick**.)*
2. Extract the ZIP (iPhone/iPad: Files app → tap the ZIP; Windows: right-click → Extract All).
3. Copy the content to the **root** of the stick: `copie_scr.sh` and the folder `CICAPPS` must be at the top level.
4. Eject the stick safely.

### 3. Start it in the car
1. Park, ignition on (engine running is best). Wait until the CIC has fully started and the map is shown.
2. Plug the stick into the glovebox USB port. A **status screen** appears and shows every step:
   - **Compatibility check** (read-only): screen, BMW software, controller, hard disk.
   - **Installed apps:** how many are installed, have an update or are new on the stick.
   - **Backup** of the installed CIC Apps and your data to the stick, if something is installed.

   - **Automatic updates** (app stick): installed apps with a newer version on the stick are updated right away. New apps
     are never installed on their own, and a newer version on the CIC is never replaced by an older one.

   Then the CIC Apps menu opens. If something does not match, a message with **Exit** stays on the screen and nothing is
   installed. If the controller cannot be read, pull the stick to exit; the message also closes after 60 seconds.
3. **Turn** the controller to select, **press** to open, **press and hold** to go back. The tile **Close**
   returns to the BMW menu; the menu also closes after 2 minutes without input.
   (German labels are shown in italics below.)

### 4. Install, update, uninstall
1. Open the tile **Manage** (*Verwalten*). Every app shows its state: **not installed**, **installed**,
   **Update 0.1.0 → 0.2.0** or **newer than stick**.
2. Press an app that is not installed to mark it for **Install**. Press an installed app to **Uninstall** it right away or
   mark it. Or use **Install / update all**
   (*Alle installieren / aktualisieren*).
3. Select **Run** (*Ausführen*) and confirm with **Yes**. The status screen shows the progress of every app,
   then the result is shown, e.g. “4 done, 0 errors”.
4. **Backup:** before every change the current state is saved to `CICAPPS/BACKUP` on the stick and verified; without a
   backup nothing is changed. The last two states are kept. **Restore backup from the stick** in *Manage* brings the
   earlier state back. The flash memory and BMW files are never changed, so they need no backup.
5. From now on the small **start stick** is enough. To update later, plug in a new app stick:
   installed apps are updated automatically, your data is kept. **Uninstall all** or the **uninstall stick** removes everything.
6. The menus use the language of the stick you plug in; the installation remembers it as well. To switch,
   build a new start or app stick in the other language.

**Where are apps installed?** Only in `/mnt/hbdebug/cicapps` on the CIC hard disk:

```
/mnt/hbdebug/cicapps/
  bin/cicapps      the program (launcher and all apps)
  INSTALLED.TXT    which apps are installed, with versions
  data/            your data and settings (fuel log, trips, service log, high scores …)
```

Nothing is written to the flash memory and no BMW file is changed. Every copy is verified and free space is
checked first. All apps can be installed side by side and next to CarPlay/Android Auto (bmw-cic-mmi): they share
one program and one folder, only one app runs at a time and each app has its own data files. Starting without a
stick (an entry in the BMW menu) is planned.

### 5. Parked-only functions
Games, clearing fault codes and switching xDrive off work only while parked. If the speed is unknown, the app asks
**Is the car parked?** (*Steht das Fahrzeug?*). Choose **Parked – start** only if the car really stands still. The
confirmation ends when CIC Apps closes or as soon as a speed above zero is received.

### 6. The sticks
| Stick | Use it to |
|---|---|
| App stick 🔒 locked | open the menu and install, update or uninstall apps |
| Start stick 🔒 locked | start the apps installed on the CIC (contains no program) |
| Uninstall stick | remove CIC Apps and its data from the CIC |
| Emergency stick | give screen and controller back to the BMW menu and clear the crash lock |
| Test stick | check with a 15-second test image that your CIC runs self-built programs |
| Analysis stick | test plus a read-only copy of the CIC flash for development (private – do not share) |

### 7. Troubleshooting
- **Nothing happens:** the stick was plugged in before the CIC had started, wrong USB port, not FAT32/MBR, or the
  files are not in the root folder.
- **“CIC not compatible”:** this CIC is not supported (yet); `CICAPPS/LOG/COMPAT.TXT` contains the reason.
- **Screen stuck on CIC Apps:** pull the stick and plug in the emergency stick. As a last resort restart the CIC by
  holding the radio on/off button for about 30 seconds.
- **No menu after a crash:** a crash lock prevents restart loops until the CIC restarts; the emergency stick clears it.
- **Logs** are written to `CICAPPS/LOG` on the stick.

## Safety
- Every app, start, test and analysis stick checks compatibility when plugged in; menu and installation stay locked
  unless the check passes.
- Never writes to the flash memory, never stops HmiMain (the BMW interface), never changes BMW files.
- The 0.9.0 source checks multiple BMW priority signals. The test keeps recording in the background after a veto; it does not force the screen back in P. Vehicle validation pending.
- Reads HmiMain's memory to get the controller and vehicle values. The only value written there makes the BMW menu ignore the
  controller while CIC Apps is open; it is restored on every exit (at the latest by restarting the CIC).
- Clearing faults and switching xDrive off only while parked, after a confirmation; the fault list is saved first.
- Reversing camera, parking sensors, warnings and phone calls have priority over the apps.

## Development
```
make test      # logic, tool, installer and web tests, rule check
make sh4check  # compile all CIC sources for SH4 (no floating point)
make site      # preview pictures and store page in docs/
```
Folders: `base/` (graphics, fonts, UI, input, vehicle data, diagnostics, installation, CIC and PC platform) ·
`launcher/` (launcher, app manager) · `apps/<id>/` (code and `app.ini`) · `docs/` (store page and documents) ·
`stick/` (stick script) · `tools/` · `tests/`. Catalog: `cic-repo.json`.
More: [installation details](docs/INSTALLATION.md) · [building](docs/BUILD.md) · [vehicle data](docs/DATA.md) ·
[car test checklist](docs/TESTING.md)

## License
Not decided yet (all rights reserved until a license is added). `apps/doom/port/` is GPL-2.0-or-later.
Third-party notices: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
