# Installation details

> [!CAUTION]
> **Do not install yet.** Nothing has been tested in a car; the app and start sticks are locked in the store.
> This page describes how installing is meant to work later.

The step-by-step guide for users is in the [README](../README.md#installation-guide) and on the
[store page](https://namelsmissing.github.io/cic-apps/#guide). This page describes what happens technically.

## How the stick starts
When a FAT32 stick is plugged into the glovebox port of a running CIC, the CIC runs `copie_scr.sh` from the stick
root. The file must be encoded; the store does this automatically. The script copies the program to `/tmp/cicapps_cicapps`,
verifies the copy and starts it. The program draws on its own display layer next to the BMW interface (HmiMain)
and gives the screen back when it closes.

## Status screen, compatibility check and backup
The program opens its own display layer first and shows every step (`base/boot.c`, `base/status.c`). Checked are:

1. the system is QNX (script) and the SH4 program starts,
2. the screen is 1280×480,
3. HmiMain is running and readable,
4. its controller code has the known structure and the controller object is found.

The result is written to `CICAPPS/LOG/COMPAT.TXT` (`result=ok` or `result=no` with `reason=`) and to `/tmp/cicapps_compat`.
The script refuses every installation job without `ok`. If a step fails, the message stays for up to 60 seconds; **Exit**
works as soon as the controller is readable, otherwise pull the stick. If the program itself cannot start, nothing can be
shown – the reason is then in `START.TXT`.

**Backup** (`base/backup.c`): program, `INSTALLED.TXT` and app data are copied to `CICAPPS/BACKUP/1` or `2` – always to the slot
that does not hold the last good backup – read back and compared. It runs after the check and again directly before every
installation job; if it fails, nothing is changed (on the start stick it is only a warning at startup). *Restore backup*
returns the state before the current one, or the last backup when nothing is installed. Doom's program and game data are
not part of it. BMW files and the flash memory are never changed; the analysis stick can copy the flash (read-only).

**Automatic updates** (app stick only): after check and backup, installed apps with a newer version on the stick are updated
before the menu opens, including the program itself. New apps are not installed and nothing is downgraded. This runs
once per plug-in; if an update fails, the app manager opens with the error.

While the stick script works on a job, `cicapps --status` shows its progress file `/tmp/cicapps_progress`.

In 0.9.0 a BMW priority event or uncertain status suppresses the test display and final screen (see [Testing](TESTING.md)).
Earlier test and analysis sticks show the same screen, check with `probe check`, and leave the result on the screen until the
stick is removed (at most 60 seconds). Emergency and uninstall sticks always run and show nothing.

## What the app manager does
The tile *Verwalten* (Manage) compares `CICAPPS/MANIFEST.TXT` on the stick with `/mnt/hbdebug/cicapps/INSTALLED.TXT`
on the CIC and lets you choose an action per app. *Ausführen* (Run) writes a job file and closes the program; the
stick script then:

1. checks every job (known app, version present on the stick, valid name),
2. checks the free space on the hard disk,
3. copies the program as `cicapps.new`, verifies it byte by byte and only then replaces the old one,
4. updates `INSTALLED.TXT`,
5. reopens the app manager with the result (`n erledigt, m Fehler` = n done, m errors).

On the first installation, data from the stick (`CICAPPS/data`) is copied to the CIC. Updates keep the data.
Uninstalling a single app keeps its data, so a later reinstall finds it again. *Alles deinstallieren* (uninstall
all) and the uninstall stick remove `/mnt/hbdebug/cicapps` completely.

## Files on the CIC
```
/mnt/hbdebug/cicapps/
  bin/cicapps        program: launcher and all built-in apps
  bin/doom           only when Doom is installed (separate program)
  doom/*.wad         Doom game data
  INSTALLED.TXT      core=<version>, app=<id>|<version>
  data/              data and settings of all apps (one file set per app)
```
Nothing is written outside this folder except temporary files `/tmp/cicapps_*`. The flash memory and BMW files are
never changed. The rules are enforced by `tools/stick_check.py` for every stick and tested in
`tests/test_installer.py` (including a check that a neighbouring folder such as CarPlay's stays untouched).

## Running side by side
- All built-in apps are part of one program; the launcher opens exactly one at a time.
- Each app stores its own files in `data/`.
- CarPlay/Android Auto (bmw-cic-mmi) use their own folders and plugin files, which CIC Apps never touches. CIC Apps
  uses its own display layer number and returns the controller when it closes.
- Doom runs as a separate program only after the menu has closed.

## Safety mechanisms
- **Crash lock:** after an abnormal exit the script returns the screen and keeps `/tmp/cicapps_lock` until the CIC
  restarts, so nothing restarts in a loop. The emergency stick clears the lock.
- **Loop guard:** at most 20 program runs per stick insertion.
- **Controller:** while CIC Apps is open, one value in HmiMain's memory makes the BMW menu ignore the controller.
  It is restored on every exit, by the emergency stick, and at the latest by a CIC restart.
- **Coding** is only read (`codingtool get`), never written.

## Planned: entry in the BMW menu
Starting without a stick requires an HMI plugin in `/mnt/EFS_RO/Hmi/data/ro/Plugins/<three letters>` and the coding
`REMOTE_HMI = aktiv` (the same mechanism CarPlay uses). This comes after the test stick has confirmed that
self-built programs run on the CIC. No autostart before stable tests in a car, and only with a crash lock.

## CIC shell: what works
Learned from car test 1 (2026-12-26) and the bmw-cic-mmi installer. `tools/cic_lib.py` rejects scripts that break these
rules, and `tests/test_installer.py` runs the script in an environment with the same limits.

- `/tmp` is RAM (shared memory): single files only – no folders, no rename. Files are always written as a whole.
- `mkdir` works for one level only (`mkdir -p` fails); there is no `rmdir` and no `expr`.
- Only commands known to exist are used: `cp`, `rm`, `mv`, `mkdir`, `chmod`, `ls`, `sleep`, `sync`, `df`. Copies are compared
  by our own program (`--verify`), because `cmp` is not known to exist.
- In ksh patterns such as `${x#*"|"}` the `|` must be quoted.
