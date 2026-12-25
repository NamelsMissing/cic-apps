# CIC Apps

Custom apps for the BMW **CIC HIGH** head unit (CIC Professional, 1280×480, iDrive controller), with a public
app store that builds the USB stick right in your browser.

**👉 App store / stick builder: https://namelsmissing.github.io/cic-apps/** (German UI)

> Independent hobby project, not affiliated with BMW. **Beta – not yet tested in a car.** Use at your own risk.
> Not for CCC, NBT, NBT EVO or the small-screen CIC.

## Status (0.2.0)
- 14 apps and a launcher run in the PC preview (all store pictures are real preview renders).
- A test stick checks in the car whether self-built programs run (free toolchain, no QNX SDK).
- The app stick for the car follows after that test. Vehicle data and diagnostics still need a confirmed path from the CIC.

## Apps
Cockpit, Sport displays, Performance timer, Ambient mode, Mini view, DPF, Fault memory (read and clear: one fault,
one ECU or all), System info, Data source, Fuel log, Driving log, "Warnschlange" (snake game, parked only),
Freedoom (not in the stick yet), xDrive (detects xDrive, rear-wheel drive until ignition off).

## How it works
1. Open the store, pick apps, **build the stick** – the ZIP is created in the browser.
2. Copy its content to the root of a FAT32 stick; car parked, CIC fully booted, glovebox USB.
3. The CIC runs `copie_scr.sh` from the stick: launcher on its own display layer, nothing is installed.
   Turn = select, press = open, long press = back. Two minutes without input → back to the BMW menu.

## Safety
Never writes flash, never stops HmiMain, never changes BMW files. Reads HmiMain's memory; the only value written
makes the BMW menu ignore the knob while CIC Apps is open and is restored on every exit. Clearing faults and
turning xDrive off only while parked and after a confirmation; games only while parked.

## License
Not decided yet (all rights reserved until a license is added). `apps/freedoom/port/` is GPL-2.0-or-later.
See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
