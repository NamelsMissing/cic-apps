#!/usr/bin/env python3
"""Tests der Werkzeuge: Kodierer, Stick-Bau, Stick-Pruefung, Katalog."""
import io
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import cic_lib  # noqa: E402
import cicenc  # noqa: E402
import stick_build  # noqa: E402
import stick_check  # noqa: E402

SAMPLE = Path("/mnt/bmw-data/Tools/BMW0147/1b export CIC Maps Update/copie_scr.sh")


def fake_elf(machine=42, etype=2) -> bytes:
    return b"\x7fELF" + bytes([1, 1, 1, 0]) + bytes(8) + struct.pack("<HHI", etype, machine, 1) + bytes(28) + b"x" * 64


class Enc(unittest.TestCase):
    def test_roundtrip(self):
        data = bytes(range(256)) * 3
        self.assertEqual(cicenc.transform(cicenc.transform(data)), data)
        self.assertNotEqual(cicenc.transform(data), data)

    def test_known_prefix(self):
        # feste Erwartung: kodiertes "#!/bin/ksh" (aus diesem Verfahren, schuetzt vor versehentlichen Aenderungen)
        enc = cicenc.transform(b"#!/bin/ksh")
        self.assertEqual(cicenc.transform(enc), b"#!/bin/ksh")
        self.assertEqual(len(enc), 10)

    @unittest.skipUnless(SAMPLE.exists(), "Fremdbeispiel nicht vorhanden")
    def test_real_sample_decodes(self):
        plain = cicenc.transform(SAMPLE.read_bytes())
        self.assertTrue(plain.startswith(b"#!/bin/ksh"))


class Stick(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.bin = Path(self.tmp.name) / "bin"
        self.bin.mkdir()
        (self.bin / "cicapps").write_bytes(fake_elf())

    def tearDown(self):
        self.tmp.cleanup()

    def build(self, apps="all", notfall=False, probe=False, mode=None):
        out = Path(self.tmp.name) / "s.zip"
        return stick_build.build(self.bin, out, apps.split(","), notfall, probe, mode=mode), out

    def test_build_all_ok(self):
        res, out = self.build()
        self.assertEqual(stick_check.check_zip_bytes(out.read_bytes()), [])
        self.assertNotIn("doom", res["apps"])  # Programm fehlt -> nicht auf dem Stick
        z = zipfile.ZipFile(out)
        man = z.read("CICAPPS/MANIFEST.TXT").decode()
        self.assertIn("app=cockpit|", man)
        plain = cicenc.transform(z.read("copie_scr.sh")).decode()
        self.assertTrue(plain.startswith("#!/bin/ksh"))
        self.assertIn("MODE=apps", plain)

    def test_doom_included_when_present(self):
        (self.bin / "doom").write_bytes(fake_elf())
        (self.bin / "freedoom1.wad").write_bytes(b"IWAD" + bytes(100))
        res, out = self.build("doom,snake")
        self.assertEqual(res["apps"], ["snake", "doom"])
        z = zipfile.ZipFile(out)
        self.assertIn("CICAPPS/doom/freedoom1.wad", z.namelist())
        man = z.read("CICAPPS/MANIFEST.TXT").decode()
        self.assertIn("app=doom|", man)
        self.assertIn("has=cockpit|", man)       # Kern enthaelt alle eingebauten Apps
        self.assertNotIn("app=cockpit|", man)    # angeboten werden nur die gewaehlten

    def test_language(self):
        res, out = self.build("cockpit")
        z = zipfile.ZipFile(out)
        self.assertIn("lang=en", z.read("CICAPPS/MANIFEST.TXT").decode())
        self.assertIn("Prepare the stick", z.read("CICAPPS/README.TXT").decode())
        out2 = Path(self.tmp.name) / "de.zip"
        stick_build.build(self.bin, out2, ["cockpit"], lang="de")
        z = zipfile.ZipFile(out2)
        self.assertIn("lang=de", z.read("CICAPPS/MANIFEST.TXT").decode())
        self.assertIn("Stick vorbereiten", z.read("CICAPPS/README.TXT").decode())
        self.assertEqual(stick_check.check_zip_bytes(out2.read_bytes()), [])
        with self.assertRaises(SystemExit):
            stick_build.build(self.bin, out2, ["cockpit"], lang="fr")

    def test_start_and_uninstall(self):
        for mode in ("start", "uninstall"):
            (self.bin / "cicapps").unlink(missing_ok=True)
            res, out = self.build(mode=mode)
            names = zipfile.ZipFile(out).namelist()
            self.assertFalse(any(n.startswith("CICAPPS/bin/") for n in names), mode)
            plain = cicenc.transform(zipfile.ZipFile(out).read("copie_scr.sh")).decode()
            self.assertIn(f"MODE={mode}", plain)

    def test_notfall(self):
        res, out = self.build(notfall=True)
        self.assertEqual(res["apps"], [])
        plain = cicenc.transform(zipfile.ZipFile(out).read("copie_scr.sh")).decode()
        self.assertIn("MODE=notfall", plain)

    def test_probe_mode(self):
        (self.bin / "probe").write_bytes(fake_elf())
        (self.bin / "cicapps").unlink()
        res, out = self.build(probe=True)
        self.assertEqual(res["mode"], "probe")
        z = zipfile.ZipFile(out)
        self.assertIn("CICAPPS/bin/probe", z.namelist())
        self.assertNotIn("CICAPPS/bin/cicapps", z.namelist())
        plain = cicenc.transform(z.read("copie_scr.sh")).decode()
        self.assertIn("MODE=probe", plain)
        self.assertEqual(stick_check.check_zip_bytes(out.read_bytes()), [])
        res, out = self.build(notfall=True)  # Notfall geht auch nur mit probe
        self.assertIn("CICAPPS/bin/probe", zipfile.ZipFile(out).namelist())

    def test_wrong_binary_rejected(self):
        (self.bin / "cicapps").write_bytes(fake_elf(machine=62))  # x86-64
        with self.assertRaises(SystemExit):
            self.build()

    def test_unknown_app_rejected(self):
        with self.assertRaises(SystemExit):
            self.build("gibtsnicht")

    def test_check_detects_tampering(self):
        _, out = self.build()
        src = zipfile.ZipFile(out)
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            for n in src.namelist():
                d = src.read(n)
                if n == "copie_scr.sh":
                    d = cicenc.transform(cicenc.transform(d).replace(b"exit 0\n", b"cat /dev/fs0 > x\nexit 0\n", 1))
                z.writestr(n, d)
        problems = stick_check.check_zip_bytes(buf.getvalue())
        self.assertTrue(any("Flash" in p for p in problems), problems)
        self.assertTrue(any("Pruefsumme" in p for p in problems), problems)

    def test_template_passes_rules(self):
        text = (ROOT / "stick/copie_scr.tmpl.sh").read_text(encoding="utf-8")
        self.assertEqual(cic_lib.check_script(text), [])

    def test_rules_catch_bad_lines(self):
        self.assertEqual(cic_lib.check_script('        cp /dev/fs0 "$LOGD/fs0.img"'), [])   # einziger erlaubter Zugriff: lesen
        # Eigenheiten des CIC (Auto-Test 1)
        for bad in ['cat /dev/fs0 >"$LOGD/fs0.img"', "cp /dev/fs0 /mnt/x", "cp x /dev/fs0", 'cp /dev/fs0 "$LOGD/fs0.img" /dev/fs0', "ls | head -3",
                    "X=$(cat /tmp/x)", 'mkdir -p "$CA/x"', 'mkdir "$T"', 'echo a >>"${T}_x"', 'mv -f a "${T}_x"', "v=${l#*|}", "a=${b#c}; rm -rf /x"]:
            self.assertTrue(cic_lib.check_script(bad), bad)
        for bad in ["cat /dev/fs0 > /tmp/x", "echo x > /dev/fs0", "dd if=x of=/dev/fs0", "slay HmiMain", "codingtool set gHMI fX vAKTIV", "cp x /mnt/EFS_RO/bin/y", "dd if=a of=b", "mount -uw /mnt/EFS_RO"]:
            self.assertTrue(cic_lib.check_script(bad), bad)
        self.assertEqual(cic_lib.check_script("# slay HmiMain im Kommentar"), [])

    def test_forbidden_files(self):
        self.assertTrue(cic_lib.check_filename("CICAPPS/key.pem"))
        self.assertTrue(cic_lib.check_filename("fs0.img"))
        self.assertTrue(cic_lib.check_filename("CICAPPS/Leer zeichen.txt"))
        self.assertEqual(cic_lib.check_filename("CICAPPS/bin/cicapps"), "")


NODE = shutil.which("node")


@unittest.skipUnless(NODE, "node fehlt")
class WebBuilder(unittest.TestCase):
    """docs/stickbuilder.js (Webseite) muss einen Stick bauen, den stick_check.py annimmt und der zum Python-Bau passt."""

    def run_js(self, mode, bindir, apps="", lang="en"):
        out = Path(self.tmp.name) / f"js-{mode}.zip"
        r = subprocess.run([NODE, str(ROOT / "tools/stick_js_build.cjs"), mode, str(out), apps, str(bindir), lang],
                           capture_output=True, text=True)
        return r, out

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.bin = Path(self.tmp.name) / "bin"
        self.bin.mkdir()
        (self.bin / "probe").write_bytes(fake_elf())
        (self.bin / "cicapps").write_bytes(fake_elf())

    def tearDown(self):
        self.tmp.cleanup()

    def test_modes_pass_check(self):
        for mode, apps in (("probe", ""), ("notfall", ""), ("analyse", ""), ("start", ""), ("uninstall", ""), ("apps", "cockpit,fehler,xdrive")):
            r, out = self.run_js(mode, self.bin, apps)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(stick_check.check_zip_bytes(out.read_bytes()), [], mode)

    def test_same_script_as_python(self):
        r, out = self.run_js("probe", self.bin)
        self.assertEqual(r.returncode, 0, r.stderr)
        py = Path(self.tmp.name) / "py.zip"
        stick_build.build(self.bin, py, ["all"], probe=True)
        zj, zp = zipfile.ZipFile(out), zipfile.ZipFile(py)
        self.assertEqual(zj.read("copie_scr.sh"), zp.read("copie_scr.sh"))
        self.assertEqual(zj.read("CICAPPS/README.TXT"), zp.read("CICAPPS/README.TXT"))
        self.assertEqual(zj.read("CICAPPS/bin/probe"), zp.read("CICAPPS/bin/probe"))
        self.assertEqual(sorted(zj.namelist()), sorted(zp.namelist()))
        for z in (zj, zp):   # Rechte im ZIP: sonst laesst sich ein Ordner nach dem Entpacken nicht oeffnen
            for i in z.infolist():
                self.assertEqual(i.external_attr >> 16 & 0o777, 0o755 if i.is_dir() else 0o644, i.filename)
        r, out = self.run_js("probe", self.bin, "", "de")
        self.assertEqual(r.returncode, 0, r.stderr)
        stick_build.build(self.bin, py, ["all"], probe=True, lang="de")
        self.assertEqual(zipfile.ZipFile(out).read("CICAPPS/README.TXT"), zipfile.ZipFile(py).read("CICAPPS/README.TXT"))
        r, out = self.run_js("apps", self.bin, "cockpit,fehler")
        self.assertEqual(r.returncode, 0, r.stderr)
        stick_build.build(self.bin, py, ["cockpit", "fehler"])
        mj = [l for l in zipfile.ZipFile(out).read("CICAPPS/MANIFEST.TXT").decode().splitlines() if not l.startswith("built=")]
        mp = [l for l in zipfile.ZipFile(py).read("CICAPPS/MANIFEST.TXT").decode().splitlines() if not l.startswith("built=")]
        self.assertEqual(mj, mp)

    def test_pictures_only_with_bilder(self):
        pics = Path(self.tmp.name) / "pics"
        pics.mkdir()
        (pics / "a.gif").write_bytes(b"GIF89a" + bytes(20))
        res, out = Path(self.tmp.name), Path(self.tmp.name) / "p.zip"
        stick_build.build(self.bin, out, ["bilder", "cockpit"], pictures=pics)
        self.assertIn("CICAPPS/bilder/a.gif", zipfile.ZipFile(out).namelist())
        self.assertEqual(stick_check.check_zip_bytes(out.read_bytes()), [])
        stick_build.build(self.bin, out, ["cockpit"], pictures=pics)
        self.assertNotIn("CICAPPS/bilder/a.gif", zipfile.ZipFile(out).namelist())

    def test_errors(self):
        r, _ = self.run_js("apps", self.bin, "")
        self.assertNotEqual(r.returncode, 0)
        (self.bin / "probe").write_bytes(fake_elf(machine=62))
        r, _ = self.run_js("probe", self.bin)
        self.assertNotEqual(r.returncode, 0)


class Manager(unittest.TestCase):
    """Verwalten in der PC-Vorschau: installierte App druecken -> direkt deinstallieren, vormerken oder abbrechen."""
    def run_sim(self, script):
        d = Path(tempfile.mkdtemp(prefix="cicman-"))
        try:
            (d / "MANIFEST.TXT").write_text("stick=0.7.0\napp=cockpit|0.1.1\napp=sport|0.1.1\n")
            (d / "INSTALLED.TXT").write_text("core=0.7.0\napp=cockpit|0.1.1\n")
            subprocess.run([str(ROOT / "out/pc/cicsim"), "--lang", "de", "--app", "manager", "--data", str(d / "data"), "--stickman", str(d / "MANIFEST.TXT"),
                            "--inst", str(d / "INSTALLED.TXT"), "--out", str(d), "--script", script], check=True, capture_output=True)
            req = d / "data/install.req"
            return req.read_text() if req.exists() else None
        finally:
            shutil.rmtree(d)

    def test_uninstall_from_app_stick(self):
        self.assertEqual(self.run_sim("press; turn -1; turn -1; press"), "uninstall cockpit\n")
        self.assertIsNone(self.run_sim("press; press"))                       # Vorauswahl ist Abbrechen
        self.assertIsNone(self.run_sim("press; turn -1; press"))              # nur vorgemerkt
        # vorgemerkt + andere App zum Installieren: zusammen ausfuehren (2 Apps, Alle, Ausfuehren)
        self.assertEqual(self.run_sim("press; turn -1; press; turn 1; press; turn 2; press; turn -1; press"),
                         "uninstall cockpit\ninstall sport 0.1.1\n")

class StoreLock(unittest.TestCase):
    def test_apps_locked(self):
        """Solange im Auto nichts getestet ist: App-Programm nicht veroeffentlicht, Seite gesperrt."""
        index = json.loads((ROOT / "docs/bin/index.json").read_text(encoding="utf-8"))
        self.assertIs(index["apps_locked"], True)
        self.assertEqual(list(index["files"]), ["probe"])
        self.assertEqual(sorted(p.name for p in (ROOT / "docs/bin").iterdir()), ["index.json", "probe"])
        self.assertIn('<body class="locked">', (ROOT / "docs/index.html").read_text(encoding="utf-8"))
        self.assertIn("bins.apps_locked !== false", (ROOT / "docs/store.js").read_text(encoding="utf-8"))

class Catalog(unittest.TestCase):
    def test_catalog_current(self):
        self.assertEqual((ROOT / "cic-repo.json").read_text(encoding="utf-8"), cic_lib.catalog_text())

    def test_all_apps(self):
        ids = [a["id"] for a in cic_lib.load_apps()]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertEqual(sorted(ids), sorted(p.parent.name for p in (ROOT / 'apps').glob('*/app.ini')))


if __name__ == "__main__":
    unittest.main(verbosity=1)
