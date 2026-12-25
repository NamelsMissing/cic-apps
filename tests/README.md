# tests

`make test`: `test_base.c` (base, shell, parked check), `test_apps.c` (app logic, GIF decoder, install state),
`test_knob.c` (controller core against a synthetic HmiMain image), `test_tools.py` (encoding, sticks, catalog,
browser builder), `test_installer.py` (stick script flow with dash and bash --posix).
`qnx_shim/` contains placeholder headers for the SH4 syntax check only (no real QNX values).
