#!/usr/bin/env python3
"""Ablauftest des Stick-Skripts (Installieren, Aktualisieren, Deinstallieren, Start-, Notfall- und
Deinstallations-Stick) mit dash, bash --posix und mksh (Verwandte der CIC-ksh). Der Test ahmt das CIC nach: nur belegte
Befehle, mkdir ohne -p, /tmp ohne Ordner und ohne Umbenennen (daran scheiterte Auto-Test 1). Stick, Festplatte (/mnt/hbdebug) und /tmp sind Testordner;
ein Ersatzprogramm fuer cicapps schreibt die Auftraege, wie es das Menue "Apps verwalten" tut."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TEMPLATE = (ROOT / "stick" / "copie_scr.tmpl.sh").read_text(encoding="utf-8")
MKSH = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/ksh/mksh")
KSH = shutil.which("mksh") or (str(MKSH) if MKSH.exists() else None)
# Befehle, die auf dem CIC belegt sind (Referenz bmw-cic-mmi); alles andere fehlt im Test
TOOLS = ("cp", "rm", "chmod", "ls", "sleep", "sync", "df")
WRAP_MKDIR = """#!/bin/sh
case "$1" in -*) echo "mkdir: $*: CIC kann kein mkdir $1" >&2; exit 1 ;; "$CA_TMP"*) echo "mkdir: $1: /tmp ist shmem" >&2; exit 1 ;; esac
exec /bin/mkdir "$@"
"""
WRAP_MV = """#!/bin/sh
for a in "$@"; do case "$a" in "$CA_TMP"*) echo "mv: $a: Cross-device link" >&2; exit 1 ;; esac; done
exec /bin/mv "$@"
"""

FAKE = r"""#!/bin/sh
PATH=/usr/bin:/bin
[ "$1" = --verify ] && exec cmp -s "$2" "$3"
echo "ARGS $*" >>"$CA_TEST_LOG"
case "$1" in
--restore) echo "RESTORE" >>"$CA_TEST_LOG"; exit 0 ;;
--status) # Status-Bildschirm: laeuft neben der Installation, bis das Skript "end=" schreibt
    [ -n "$CA_TEST_STATUS_RC" ] && exit "$CA_TEST_STATUS_RC"
    n=0
    while ! grep -q "^end=" "${CA_TMP}_progress" 2>/dev/null && [ $n -lt 200 ]; do sleep 0.05; n=$((n + 1)); done
    sed -n "/./s/^/PROGRESS /p" "${CA_TMP}_progress" >>"$CA_TEST_LOG"
    exit 0 ;;
esac
if [ "${CA_TEST_CHECK:-0}" != 0 ]; then echo no >"${CA_TMP}_compat"; exit "$CA_TEST_CHECK"; fi
[ -n "$CA_TEST_NOCOMPAT" ] || echo ok >"${CA_TMP}_compat"
step=$(head -n 1 "$CA_TEST_PLAN")
tail -n +2 "$CA_TEST_PLAN" >"$CA_TEST_PLAN.x"; mv "$CA_TEST_PLAN.x" "$CA_TEST_PLAN"
case "$step" in
auto:*) printf '%b' "${step#auto:}" >"${CA_TMP}_install.req"; echo 1 >"${CA_TMP}_auto"; exit 20 ;;
req:*) printf '%b' "${step#req:}" >"${CA_TMP}_install.req"; exit 20 ;;
res) echo "RES-BEGIN" >>"$CA_TEST_LOG"; cat "${CA_TMP}_install.res" >>"$CA_TEST_LOG" 2>/dev/null; echo "RES-END" >>"$CA_TEST_LOG"; exit 0 ;;
rc:*) exit "${step#rc:}" ;;
*) exit 0 ;;
esac
"""


class Installer(unittest.TestCase):
    def setUp(self):
        self.d = Path(tempfile.mkdtemp(prefix="cicinst-"))
        self.usb, self.hb, self.tmp = self.d / "usb", self.d / "hb", self.d / "tmp" / "cicapps"
        (self.usb / "CICAPPS" / "bin").mkdir(parents=True)
        (self.usb / "CICAPPS" / "data").mkdir()
        self.hb.mkdir()
        (self.hb / "cpl").mkdir()                        # fremder Ordner (CarPlay) - darf nie angefasst werden
        (self.hb / "cpl" / "CPPlugin.so").write_text("carplay")
        (self.d / "tmp").mkdir()
        self.bin = self.d / "cicbin"
        self.bin.mkdir()
        for t in TOOLS:
            (self.bin / t).symlink_to(shutil.which(t))
        for name, text in (("mkdir", WRAP_MKDIR), ("mv", WRAP_MV)):
            (self.bin / name).write_text(text)
            (self.bin / name).chmod(0o755)
        self.log = self.d / "fake.log"
        self.plan = self.d / "plan"

    def tearDown(self):
        shutil.rmtree(self.d)

    def stick(self, version, mode="apps", apps=(), has=(), binary="v1", doom=False, lang=None):
        a = self.usb / "CICAPPS"
        for f in ("bin/cicapps", "bin/doom", "MANIFEST.TXT"):
            if (a / f).exists():
                (a / f).unlink()
        if binary:
            (a / "bin" / "cicapps").write_text(FAKE + f"# {binary}\n")
        if doom:
            (a / "bin" / "doom").write_text("#!/bin/sh\necho DOOM \"$@\" >>\"$CA_TEST_LOG\"\nexit 0\n")
            (a / "doom").mkdir(exist_ok=True)
            (a / "doom" / "freedoom1.wad").write_bytes(b"IWAD" + bytes(2000))
        lines = [f"stick={version}", f"mode={mode}"] + ([f"lang={lang}"] if lang else []) + [f"has={i}|{v}" for i, v in has] + [f"app={i}|{v}" for i, v in apps]
        (a / "MANIFEST.TXT").write_text("\n".join(lines) + "\n")
        script = TEMPLATE.replace("@VERSION@", version).replace("@MODE@", mode)
        (self.d / "copie_scr.sh").write_text(script)

    def run_script(self, shell, plan, check=0, system="QNX", **extra):
        self.plan.write_text("".join(p + "\n" for p in plan))
        if self.log.exists():
            self.log.unlink()
        env = dict(os.environ, CA_USB=str(self.usb), CA_HB=str(self.hb), CA_TMP=str(self.tmp), CA_PATH=str(self.bin),
                   CA_TEST_LOG=str(self.log), CA_TEST_PLAN=str(self.plan),
                   CA_TEST_CHECK=str(check), CA_OS=system, **extra)
        r = subprocess.run(shell + [str(self.d / "copie_scr.sh")], env=env, capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr)
        return self.log.read_text() if self.log.exists() else ""

    def left(self):
        """Dateien von uns in /tmp"""
        return sorted(p.name for p in self.tmp.parent.iterdir())

    def installed(self):
        f = self.hb / "cicapps" / "INSTALLED.TXT"
        return sorted(l for l in f.read_text().splitlines() if l) if f.exists() else []

    def check_untouched(self):
        self.assertEqual((self.hb / "cpl" / "CPPlugin.so").read_text(), "carplay")
        self.assertEqual(self.left(), [])

    def compat(self):
        return (self.usb / "CICAPPS" / "LOG" / "COMPAT.TXT").read_text().splitlines()

    def compat_scenario(self, sh):
        """Das Programm prueft selbst (sichtbar). Ohne Freigabe installiert das Skript nichts."""
        has = [("cockpit", "0.1.0")]
        job = ["req:core 0.6.0\\ninstall cockpit 0.1.0\\n", "res"]
        self.stick("0.6.0", apps=has, has=has)
        for check in (3, 4, 5, 6, 7):                                # sauber beendet: keine Sperre, nichts installiert
            self.run_script(sh, job, check)
            self.assertFalse((self.hb / "cicapps").exists())
            self.assertEqual(self.left(), [])
            self.check_untouched()
        out = self.run_script(sh, job, 0, "Linux")                   # falsches System: Programm startet gar nicht
        self.assertEqual(out, "")
        self.assertEqual(self.compat()[-2:], ["reason=not QNX (Linux)", "result=no"])
        # Auftrag ohne Freigabe des Programms wird abgelehnt
        out = self.run_script(sh, job, CA_TEST_NOCOMPAT="1")
        self.assertIn("ERR - - CIC nicht als kompatibel geprueft", out)
        self.assertNotIn("PROGRESS", out)
        self.assertFalse((self.hb / "cicapps").exists())
        # Freigabe: installiert und zeigt jeden Schritt
        out = self.run_script(sh, job)
        self.assertEqual(self.installed(), ["app=cockpit|0.1.0", "core=0.6.0"])
        steps = [l[9:] for l in out.splitlines() if l.startswith("PROGRESS ")]
        self.assertEqual(steps, ["title=install", "step=core|wait|", "step=install:cockpit|wait|", "step=core|run|", "step=core|ok|",
                                 "step=install:cockpit|run|", "step=install:cockpit|ok|", "end=ok|done|"])
        # Absturz des Status-Bildschirms: Installation laeuft trotzdem, Bildschirm wird zurueckgegeben
        self.stick("0.6.1", apps=has, has=has)
        out = self.run_script(sh, ["req:core 0.6.1\\n", "res"], CA_TEST_STATUS_RC="139")
        self.assertIn("RESTORE", out)
        self.assertIn("OK core 0.6.1", out)
        # automatische Updates: ohne Fehler ins Menue, mit Fehler in die Verwaltung mit Ergebnis
        self.stick("0.6.2", apps=[("cockpit", "0.1.1")], has=[("cockpit", "0.1.1")])
        out = self.run_script(sh, ["auto:core 0.6.2\\nupdate cockpit 0.1.1\\n", "end"])
        self.assertEqual(self.installed(), ["app=cockpit|0.1.1", "core=0.6.2"])
        self.assertIn("PROGRESS step=update:cockpit|ok|", out)
        self.assertIn("--app launcher", out)
        self.assertNotIn("--app manager", out)
        out = self.run_script(sh, ["auto:update cockpit 9.9\\n", "res"])
        self.assertIn("--app manager", out)
        self.assertIn("ERR update cockpit", out)
        # Start-Stick: laeuft als Kopie aus /tmp; Deinstallation geht immer
        self.stick("0.6.1", mode="start", binary=None)
        out = self.run_script(sh, ["req:uninstall-all\\n", "end"])
        self.assertIn("PROGRESS step=remove|ok|", out)
        self.assertFalse((self.hb / "cicapps").exists())
        self.check_untouched()

    def restore_scenario(self, sh):
        """Backup vom Stick zurueckspielen: vollstaendig oder gar nicht."""
        has = [("cockpit", "0.1.0")]
        self.stick("0.6.0", apps=has, has=has, binary="neu")
        self.run_script(sh, ["req:core 0.6.0\\ninstall cockpit 0.1.0\\n", "res"])
        b = self.usb / "CICAPPS" / "BACKUP" / "2"
        out = self.run_script(sh, ["req:restore 2\\n", "res"])
        self.assertIn("ERR restore Backup unvollstaendig", out)
        self.assertIn("PROGRESS step=restore|fail|", out)
        self.assertEqual(self.installed(), ["app=cockpit|0.1.0", "core=0.6.0"])
        (b / "cicapps").write_text("altes Programm")
        (b / "data" / "tanken.csv").write_text("alt;1\n")
        (b / "INSTALLED.TXT").write_text("core=0.5.0\napp=tanken|0.1.0\napp=doom|0.2.0\n")
        for bad in ("3", "../x", ""):
            self.assertIn("ERR restore ? ungueltig", self.run_script(sh, [f"req:restore {bad}\\n", "res"]))
        out = self.run_script(sh, ["req:restore 2\\n", "res"])
        self.assertIn("OK restore 0.5.0", out)
        ca = self.hb / "cicapps"
        self.assertEqual(self.installed(), ["app=tanken|0.1.0", "core=0.5.0"])   # Doom ist nicht im Backup
        self.assertEqual((ca / "bin" / "cicapps").read_text(), "altes Programm")
        self.assertEqual((ca / "data" / "tanken.csv").read_text(), "alt;1\n")
        self.assertEqual([p.name for p in ca.rglob("*.new")], [])
        self.check_untouched()
        shutil.rmtree(ca)
        shutil.rmtree(self.usb / "CICAPPS" / "BACKUP")

    def probe_scenario(self, sh):
        """Test-Stick: jeder Schritt sichtbar, Pruefung nur lesend, Testbild, Ergebnis bleibt stehen; installiert nichts."""
        self.stick("0.6.0", mode="probe", binary=None)
        (self.usb / "CICAPPS" / "bin" / "probe").write_text("""#!/bin/sh
PATH=/usr/bin:/bin
[ "$1" = --verify ] && exec cmp -s "$2" "$3"
echo "PROBE $1" >>"$CA_TEST_LOG"
[ "$1" = check ] && { [ "${CA_TEST_CHECK:-0}" = 0 ] || echo "reason=HmiMain not found"; exit "${CA_TEST_CHECK:-0}"; }
[ "$1" = status ] || exit 0
n=0
while ! grep -q "^end=" "$2" && [ $n -lt 200 ]; do sleep 0.05; n=$((n + 1)); done
sed -n "/./s/^/PROGRESS /p" "$2" >>"$CA_TEST_LOG"
""")
        # Programm startet nicht (z. B. rc 126): kein Absturz, Protokolle da, keine Sperre
        good = (self.usb / "CICAPPS" / "bin" / "probe").read_text()
        (self.usb / "CICAPPS" / "bin" / "probe").write_text("#!/bin/sh\nexit 126\n")
        self.run_script(sh, [])
        self.assertIn("Programm startet nicht (rc 126)", (self.usb / "CICAPPS" / "LOG" / "START.TXT").read_text())
        self.assertTrue((self.usb / "CICAPPS" / "LOG" / "SYSTEM.TXT").exists())
        self.assertEqual(self.left(), [])
        (self.usb / "CICAPPS" / "bin" / "probe").write_text(good)
        for check, end in ((0, "end=ok|test_ok|"), (3, "end=fail|test_no|HmiMain not found")):
            out = self.run_script(sh, [], check).splitlines()
            self.assertEqual(sorted(l for l in out if l.startswith("PROBE ")),
                             ["PROBE bild", "PROBE check"] + (["PROBE daten"] if check == 0 else []) + ["PROBE hallo", "PROBE status", "PROBE status"])
            self.assertIn("PROGRESS end=ok|picture|", out)           # vor dem Testbild
            self.assertEqual(out[-1], "PROGRESS " + end)              # Ergebnis am Schluss
            self.assertEqual(self.compat()[-1], "result=ok" if check == 0 else "result=no")
            self.assertFalse((self.hb / "cicapps").exists())
            self.assertEqual(self.left(), [])
        # Analyse: /dev/fs0 gibt es hier nicht - der Schritt schlaegt fehl, der Test laeuft weiter
        self.stick("0.6.0", mode="analyse", binary=None)
        out = self.run_script(sh, []).splitlines()
        self.assertIn("PROGRESS step=flash|fail|", out)
        self.assertEqual(out[-1], "PROGRESS end=ok|test_ok|")
        self.assertFalse((self.usb / "CICAPPS" / "LOG" / "fs0.img").exists())
        self.assertEqual(self.left(), [])
        (self.usb / "CICAPPS" / "bin" / "probe").unlink()

    def scenario(self, sh):
        has = [("cockpit", "0.1.0"), ("tanken", "0.1.0"), ("fehler", "0.2.0")]
        # 1) Erstinstallation: Kern + zwei Apps, Daten vom Stick werden uebernommen
        self.stick("0.3.0", apps=has, has=has, binary="v030")
        (self.usb / "CICAPPS" / "data" / "tanken.csv").write_text("2026-12-01;100;5000;1799;1\n")
        out = self.run_script(sh, ["req:core 0.3.0\\ninstall cockpit 0.1.0\\ninstall tanken 0.1.0\\n", "res"])
        self.assertIn("--app manager", out)
        self.assertIn("OK core 0.3.0", out)
        self.assertEqual(self.installed(), ["app=cockpit|0.1.0", "app=tanken|0.1.0", "core=0.3.0"])
        self.assertEqual((self.hb / "cicapps" / "bin" / "cicapps").read_text(), (self.usb / "CICAPPS" / "bin" / "cicapps").read_text())
        self.assertTrue((self.hb / "cicapps" / "data" / "tanken.csv").exists())
        self.assertIn(f"--data {self.hb}/cicapps/data", out)   # nach der Installation: Daten auf der Festplatte
        self.check_untouched()
        self.assertEqual(self.left(), [])                     # /tmp aufgeraeumt
        # 2) Update: neuer Kern 0.3.1, fehler neu installiert; installierte Apps bekommen die Kern-Version
        has2 = [("cockpit", "0.1.1"), ("tanken", "0.1.0"), ("fehler", "0.3.0")]
        self.stick("0.3.1", apps=has2, has=has2, binary="v031", lang="de")
        out = self.run_script(sh, ["req:core 0.3.1\\ninstall fehler 0.3.0\\n", "res"])
        self.assertEqual(self.installed(), ["app=cockpit|0.1.1", "app=fehler|0.3.0", "app=tanken|0.1.0", "core=0.3.1", "lang=de"])
        self.assertIn("v031", (self.hb / "cicapps" / "bin" / "cicapps").read_text())
        # 3) einzelne App deinstallieren: Eintrag weg, Daten bleiben; ungueltige Auftraege werden abgelehnt
        out = self.run_script(sh, ["req:uninstall tanken\\ninstall ../../x 1.0\\ninstall cockpit 9.9\\nrm -rf /\\n", "res"])
        self.assertEqual(self.installed(), ["app=cockpit|0.1.1", "app=fehler|0.3.0", "core=0.3.1", "lang=de"])
        self.assertTrue((self.hb / "cicapps" / "data" / "tanken.csv").exists())
        self.assertIn("ERR install ? ungueltig", out)
        self.assertIn("ERR install cockpit Version nicht auf dem Stick", out)
        self.assertIn("ERR rm unbekannt", out)
        self.check_untouched()
        # 4) Start-Stick ohne Programm: installiertes Programm startet von der Festplatte
        self.stick("0.3.1", mode="start", binary=None)
        out = self.run_script(sh, ["end"])
        self.assertIn("ARGS --stick", out)
        self.assertIn(f"--inst {self.hb}/cicapps/INSTALLED.TXT", out)
        # 5) Absturz (rc 139): Bildschirm zurueck, Sperre bleibt; danach startet nichts bis zum Notfall-Stick
        self.stick("0.3.1", apps=has2, has=has2, binary="v031")
        out = self.run_script(sh, ["rc:139"])
        self.assertIn("RESTORE", out)
        self.assertIn("cicapps_lock", self.left())
        out = self.run_script(sh, ["end"])
        self.assertNotIn("ARGS --stick", out)                   # gesperrt
        self.stick("0.3.1", mode="notfall", binary="v031")
        self.run_script(sh, [])
        self.assertNotIn("cicapps_lock", self.left())
        # 6) Doom installieren (Programm + WAD), dann alles deinstallieren
        self.stick("0.3.1", apps=has2 + [("doom", "0.2.0")], has=has2 + [("doom", "0.2.0")], binary="v031", doom=True)
        out = self.run_script(sh, ["req:install doom 0.2.0\\n", "res"])
        self.assertIn("app=doom|0.2.0", self.installed())
        self.assertTrue((self.hb / "cicapps" / "doom" / "freedoom1.wad").exists())
        out = self.run_script(sh, ["req:uninstall-all\\n", "res"])
        self.assertFalse((self.hb / "cicapps").exists())
        self.check_untouched()
        # 7) Deinstallations-Stick auf einem frischen Stand
        self.stick("0.3.1", apps=has2, has=has2, binary="v031")
        self.run_script(sh, ["req:core 0.3.1\\ninstall cockpit 0.1.1\\n", "res"])
        self.assertTrue((self.hb / "cicapps").exists())
        self.stick("0.3.1", mode="uninstall", binary="v031")
        self.run_script(sh, [])
        self.assertFalse((self.hb / "cicapps").exists())
        self.check_untouched()

    def everything(self, sh):
        self.probe_scenario(sh)
        self.compat_scenario(sh)
        self.restore_scenario(sh)
        self.scenario(sh)

    def test_priority_latches(self):
        """BMW priority in any phase: still log data; never reopen the result screen."""
        for phase in ("status", "bild", "daten"):
            with self.subTest(phase=phase):
                self.stick("0.9.0", mode="probe", binary=None)
                (self.usb / "CICAPPS" / "bin" / "probe").write_text("""#!/bin/sh
[ "$1" = --verify ] && exec /usr/bin/cmp -s "$2" "$3"
echo "PHASE $*" >>"$CA_TEST_LOG"
[ "$1" = "$CA_BLOCK" ] && exit 7
exit 0
""")
                out = self.run_script(["/bin/dash"], [], CA_BLOCK=phase)
                self.assertEqual(out.count("PHASE status "), 1)
                self.assertEqual(out.count("PHASE daten "), 1)
                self.assertNotIn("PHASE restore", out)
                if phase != "daten":
                    self.assertIn(" quiet", out)
                if phase == "status":
                    self.assertNotIn("PHASE bild", out)
                self.assertIn("BMW retains display", (self.usb / "CICAPPS/LOG/START.TXT").read_text())
                self.assertEqual(self.left(), [])
                self.assertFalse((self.hb / "cicapps").exists())

    def test_dash(self):
        self.everything(["dash"])

    def test_bash_posix(self):
        self.everything(["bash", "--posix"])

    def test_mksh(self):
        if not KSH:
            self.skipTest("mksh fehlt")
        self.everything([KSH])


if __name__ == "__main__":
    unittest.main(verbosity=1)
