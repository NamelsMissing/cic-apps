# Vehicle data and diagnostics

Apps read vehicle values through `base/vdata.h` and talk to control modules through `base/vdiag.h`. Sources: **BMW
interface** (read-only, partial results in two 0.8.0 tests), **simulation** (PC preview) and **none**. Rule: unknown
driving state counts as driving; parked-only functions ask for a confirmation. A speed of 0 from the BMW interface does not
count as “parked” until it has been verified in a car; a speed above 0 always locks.

## Values read from the BMW interface
HmiMain can hold several instances of each data source. Every value is an element with its own vtable at a fixed offset, a
valid flag (+0x64) and the data (+0x7c). `base/cic/hmi_data.c` finds the vtables by symbol name, searches the objects in
memory and uses an object only if **all** known elements are where they should be – with another software version no values are
shown instead of wrong ones. Nothing is written.

| Value | Conversion | From |
|---|---|---|
| speed | raw / 64 km/h | HmiMain's own data interface |
| engine speed | raw / 4 rpm | same |
| engine and oil temperature | byte − 48 °C | same |
| torque | raw / 2 Nm | same |
| outside temperature | byte / 2 − 40 °C | same |
| range, fuel level | raw km, raw litres | same; unit assumed |
| mileage | raw km | same; unit assumed |
| power | torque × rpm / 9549 kW | calculated |
| gear, reverse, lights, doors | numbers only | meaning to be determined by the data test |

### Source version 0.9.0 (not yet tested in a car)
The reader verifies the build and selected code signatures before using the known layout. The test samples up to
four instances per source. It reads a field only if its structure still matches and BMW marks it valid. No active
subscription is requested: the presence of a field in the software does not imply live updates. Different valid
payloads in the same field are a conflict, not a reason to guess. A second outside-temperature source uses
the instrument cluster's value and unit; unsupported units are ignored. Data collection never unlocks parked-only features.

The 90-second recording in `CICAPPS/LOG/DATEN.TXT` contains changes, not a continuous stream. Times start at
the recording phase, not at USB insertion. `field.0`, `field.1`, etc. identify individual sources; an unsuffixed
field reports consensus. Status 1 = valid, 0 = unavailable, -1 = absent/read error, -2 = conflict. Only valid
payloads are logged. The combined camera entries contain display request and video state. Priority is a bit mask:
1 gear, 2 camera, 4 parking menu, 8 video, 16 BMW app, 32 uncertain, 64 motion, 128 parking sensors.
These are vetoes, not a reliable signal that the display is free. Phone and warning visibility cannot be proven
from these values. After a veto the test will not force its layer back on top, even to show a result.
Keep logs private. Do not publish vehicle data.

## Other possible sources
| Source | Delivers | Status |
|---|---|---|
| RHMI data models of an HMI plugin (`vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`, …) | speed, mileage, range, position | known from bmw-cic-mmi; needs the plugin |
| HmiMain's memory (like the controller) | see above | partial results, new logic pending car test |
| Diagnostics (UDS read requests) | engine values, DPF, wheel speeds | needs a diagnostic connection |

## Diagnostics (fault codes, xDrive)
Known from BMW diagnostic descriptions of the F series:
- Read faults: UDS `$19 02 0C`. Clear one fault: `$14` + 3-byte code; clear all faults of a module: `$14 FF FF FF`.
- xDrive: DSC (address 0x29), data identifier `0xDBE1` (`LMV_FUNKTION`): read `$22 DB E1` (1 = on, 0 = off),
  write `$2E DB E1 00|01`. Valid until the next ignition cycle. A rejection with “request out of range” means the
  function is missing, i.e. no xDrive.

**Open:** how the CIC can send diagnostic requests to other modules. Until this is solved, Fault Codes and xDrive
show “Kein Diagnosezugang” (no diagnostic connection). The analysis stick provides the data to investigate it.

Never used: security access (`$27`), flashing, bypassing feature activation.
