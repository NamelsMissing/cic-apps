# base

Gemeinsame Basis (einfaches C, gcc-3.3.5-tauglich, kein Gleitkomma):
`gfx` (Formen mit Kantenglättung), `font` (DejaVu gerastert), `ui` (Kopfzeile, Kacheln, Rundinstrumente, Listen,
Dialoge, Zahleneingabe), `input` (Drehknopf → Ereignisse, Langdruck), `vdata` (Fahrzeugdaten, Simulation),
`shell` (offene App, Stand-Sperre, Leerlauf-Ende), `fileio`/`log`/`fmt`.
`pc/` = PC-Vorschau `cicsim`. `cic/` = CIC: `main_cic.c`, `screen_cic.c` (eigene Ebene), `knob_core.c`
(Drehknopf aus HmiMain nur lesen), `probe.c` (Machbarkeitstest).
