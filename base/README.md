# base

Shared code (plain C, gcc-3.3.5 compatible, no floating point): `gfx` (anti-aliased shapes), `font` (rasterised
DejaVu), `ui` (header, tiles, gauges, lists, dialogs, number input), `icon` (supersampled, cached icons), `input`
(controller events, long press), `vdata` (vehicle values, simulation), `vdiag` (diagnostics), `pkg` (install state),
`gif`, `shell` (open app, parked check, idle exit), `fileio`/`log`/`fmt`.
`pc/` is the PC preview `cicsim`. `cic/` is the CIC platform: `main_cic.c`, `screen_cic.c` (own display layer),
`knob_core.c` (controller from HmiMain), `probe.c` (test program).
