# Vehicle data and diagnostics

Apps read vehicle values through `base/vdata.h` and talk to control modules through `base/vdiag.h`. Today there are
two sources: **none** (stick in the car) and **simulation** (PC preview). Rule: unknown driving state counts as driving;
parked-only functions ask for a confirmation instead.

## Vehicle values – possible sources
| Source | Delivers | Status |
|---|---|---|
| RHMI data models of an HMI plugin (`vehicle.speed`, `vehicle.mileage_in_km`, `vehicle.tankrange`, …) | speed, mileage, range, position | known from bmw-cic-mmi; needs the plugin |
| HmiMain's memory (like the controller) | what the BMW interface knows | to be investigated |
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
