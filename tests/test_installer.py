#!/usr/bin/env python3
"""Ablauftest des Stick-Skripts (Installieren, Aktualisieren, Deinstallieren, Start-, Notfall- und
Deinstallations-Stick) mit dash und bash --posix. Stick, Festplatte (/mnt/hbdebug) und /tmp sind Testordner;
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
SHELLS = [s for s in (["dash"], ["bash", "--posix"]) if shutil.which(s[0])]

FAKE = r"""#!/bin/sh
echo "ARGS $*" >>"$CA_TEST_LOG"
case "$1" in --restore) echo "RESTORE" >>"$CA_TEST_LOG"; exit 0 ;;
--check) echo "display=1280x480"; exit "${CA_TEST_CHECK:-0}" ;; esac
step=$(head -n 1 "$CA_TEST_PLAN")
tail -n +2 "$CA_TEST_PLAN" >"$CA_TEST_PLAN.x"; mv "$CA_TEST_PLAN.x" "$CA_TEST_PLAN"
case "$step" in
req:*) printf '%b' "${step#req:}" >"$CA_TMP/install.req"; exit 20 ;;
res) echo "RES-BEGIN" >>"$CA_TEST_LOG"; cat "$CA_TMP/install.res" >>"$CA_TEST_LOG" 2>/dev/null; echo "RES-END" >>"$CA_TEST_LOG"; exit 0 ;;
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

    def run_script(self, shell, plan, check=0, system="QNX"):
        self.plan.write_text("".join(p + "\n" for p in plan))
        if self.log.exists():
            self.log.unlink()
        env = dict(os.environ, CA_USB=str(self.usb), CA_HB=str(self.hb), CA_TMP=str(self.tmp),
                   CA_TEST_LOG=str(self.log), CA_TEST_PLAN=str(self.plan),
                   CA_TEST_CHECK=str(check), CA_OS=system)
        r = subprocess.run(shell + [str(self.d / "copie_scr.sh")], env=env, capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr)
        return self.log.read_text() if self.log.exists() else ""

    def installed(self):
        f = self.hb / "cicapps" / "INSTALLED.TXT"
        return sorted(l for l in f.read_text().splitlines() if l) if f.exists() else []

    def check_untouched(self):
        self.assertEqual((self.hb / "cpl" / "CPPlugin.so").read_text(), "carplay")
        self.assertFalse((self.tmp / "lock").exists() and not (self.tmp / "keep").exists())

    def compat(self):
        return (self.usb / "CICAPPS" / "LOG" / "COMPAT.TXT").read_text().splitlines()

    def compat_scenario(self, sh):
        """Pruefung beim Einstecken: nur bei Rueckgabe 0 gibt es Menue und Installation, sonst bleibt alles unberuehrt."""
        has = [("cockpit", "0.1.0")]
        job = ["req:core 0.5.0\\ninstall cockpit 0.1.0\\n", "res"]
        self.stick("0.5.0", apps=has, has=has)
        for check, system in ((3, "QNX"), (4, "QNX"), (5, "QNX"), (127, "QNX"), (139, "QNX"), (0, "Linux")):
            out = self.run_script(sh, job, check, system)
            self.assertNotIn("ARGS --stick", out, (check, system))    # kein Menue
            self.assertFalse((self.hb / "cicapps").exists())          # nichts installiert
            self.assertFalse(self.tmp.exists())                       # aufgeraeumt, keine Sperre
            self.assertEqual(self.compat()[-1], "result=no")
            self.check_untouched()
        self.assertIn("reason=not QNX (Linux)", self.compat())
        out = self.run_script(sh, job)
        self.assertLess(out.index("ARGS --check"), out.index("ARGS --stick"))
        self.assertEqual(self.compat()[-1], "result=ok")
        self.assertEqual(self.installed(), ["app=cockpit|0.1.0", "core=0.5.0"])
        # Start-Stick: installiertes Programm wird ebenso geprueft (z. B. nach einem Update der CIC-Software)
        self.stick("0.5.0", mode="start", binary=None)
        self.assertNotIn("ARGS --stick", self.run_script(sh, ["end"], 4))
        self.assertIn("ARGS --stick", self.run_script(sh, ["end"]))
        # Deinstallation geht immer, auch wenn die Pruefung scheitern wuerde
        self.stick("0.5.0", mode="uninstall", binary="v1")
        self.run_script(sh, [], 4, "Linux")
        self.assertFalse((self.hb / "cicapps").exists())
        self.check_untouched()

    def probe_scenario(self, sh):
        """Test-Stick: hallo, dann nur lesende Pruefung mit COMPAT.TXT, dann Testbild; installiert nichts."""
        self.stick("0.5.0", mode="probe", binary=None)
        (self.usb / "CICAPPS" / "bin" / "probe").write_text(
            '#!/bin/sh\necho "PROBE $*" >>"$CA_TEST_LOG"\n[ "$1" = check ] && exit "${CA_TEST_CHECK:-0}"\nexit 0\n')
        for check, result in ((0, "result=ok"), (4, "result=no")):
            out = self.run_script(sh, [], check)
            self.assertEqual(out.split("\n")[:3], ["PROBE hallo", "PROBE check", "PROBE bild 15"])
            self.assertEqual(self.compat()[-1], result)
            self.assertFalse((self.hb / "cicapps").exists())
            self.assertFalse(self.tmp.exists())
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
        self.assertFalse(self.tmp.exists())                     # /tmp aufgeraeumt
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
        self.assertTrue((self.tmp / "lock").exists())
        out = self.run_script(sh, ["end"])
        self.assertNotIn("ARGS --stick", out)                   # gesperrt
        self.stick("0.3.1", mode="notfall", binary="v031")
        self.run_script(sh, [])
        self.assertFalse((self.tmp / "lock").exists())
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

    def test_dash(self):
        if not any(s[0] == "dash" for s in SHELLS):
            self.skipTest("dash fehlt")
        self.probe_scenario(["dash"])
        self.compat_scenario(["dash"])
        self.scenario(["dash"])

    def test_bash_posix(self):
        if not any(s[0] == "bash" for s in SHELLS):
            self.skipTest("bash fehlt")
        self.probe_scenario(["bash", "--posix"])
        self.compat_scenario(["bash", "--posix"])
        self.scenario(["bash", "--posix"])


if __name__ == "__main__":
    unittest.main(verbosity=1)
