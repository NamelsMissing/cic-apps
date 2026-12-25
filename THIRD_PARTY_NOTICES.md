# Drittanbieter-Hinweise

## DejaVu-Schriften (in `base/font_data.c` gerastert)
Erzeugt von `tools/gen_font.py` aus DejaVu Sans / DejaVu Sans Bold (Debian `fonts-dejavu-core`).
Lizenz: Bitstream-Vera-Lizenz mit DejaVu-Änderungen (gemeinfrei). Kurzfassung: Nutzung, Kopie, Änderung und
Weitergabe erlaubt, Hinweis muss erhalten bleiben, die Schrift darf nicht allein verkauft werden.
Volltext: https://dejavu-fonts.github.io/License.html
Copyright (c) 2003 by Bitstream, Inc. All Rights Reserved. Bitstream Vera is a trademark of Bitstream, Inc.
DejaVu changes are in public domain.

## doomgeneric (nur Freedoom, NICHT im Repo)
https://github.com/ozkl/doomgeneric, Commit e257a095…, GNU GPL 2.0. Wird von `tools/freedoom/fetch.sh` geholt.
`apps/freedoom/port/dg_cicapps.c` wird damit zusammen gebaut und steht unter GPL-2.0-or-later.
Ein ausgeliefertes Freedoom-Programm ist GPL-2.0: Quelltext (Engine-Commit + diese Datei) muss mitgegeben werden.

## Freedoom Phase 1 (nur Freedoom, NICHT im Repo)
https://freedoom.github.io, Version 0.13.0, BSD-3-Clause, Copyright © 2001-2024 Contributors to the Freedoom
project. `freedoom1.wad` kommt nur auf den Stick, wenn Freedoom gewählt wird.

## Erkenntnisse ohne Code
- bmw-cic-mmi (GPL-3.0 / PolyForm Noncommercial): nur Wissen (Schnittstellen, Symbolnamen, Befehlsmuster,
  Kodierverfahren), siehe `WISSEN_CIC.md` außerhalb des Repos. Kein Code übernommen.
- Aufrufkonvention des QNX-Programmstarts: aus der Struktur eines vorhandenen QNX-SH4-Programms gelesen
  (`tools/qnxfree/start.S` ist eigener Code).
