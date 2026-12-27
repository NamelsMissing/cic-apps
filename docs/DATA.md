# Vehicle data and diagnostics

Apps read vehicle values through `base/vdata.h` and talk to control modules through `base/vdiag.h`. Sources: **BMW
interface** (in the car, read-only, not yet confirmed in a car), **simulation** (PC preview) and **none**. Rule: unknown
driving state counts as driving; parked-only functions ask for a confirmation. A speed of 0 from the BMW interface does not
count as “parked” until it has been verified in a car; a speed above 0 always locks.

## Values read from the BMW interface
HmiMain keeps the values it receives in three objects. Every value is an element with its own vtable at a fixed offset, a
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

The test stick shows these values live for 90 seconds and records every change in `CICAPPS/LOG/DATEN.TXT`.

## Other possible sources
| Source | Delivers | Status |
|---|---|---|
| RHMI data models of an HMI plugin (`vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`, …) | speed, mileage, range, position | known from bmw-cic-mmi; needs the plugin |
| HmiMain's memory (like the controller) | see above | built in, car test pending |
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
