"""Gemeinsame Hilfen der Werkzeuge: App-Steckbriefe, Katalog, ELF-Pruefung, Stick-Regeln."""
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CATALOG = ROOT / "cic-repo.json"
STICK_VERSION_FILE = ROOT / "stick" / "VERSION"
ORDER = ["cockpit", "sport", "timer", "schaltblitz", "gkraft", "leistung", "ambient", "miniview", "warmlauf", "dpf",
         "fehler", "service", "eco", "sysinfo", "daten",
         "tanken", "fahrten", "bilder", "snake", "bloecke", "doom", "xdrive", "telefon"]

# Woerter, die im (dekodierten) Stick-Skript nie vorkommen duerfen: Flash, HmiMain anhalten, Codieren,
# Schreiben in BMW-Bereiche. Die Pruefung ist bewusst grob: lieber ein Fehlalarm als ein CIC zu viel.
FORBIDDEN_SCRIPT = [
    (r"(?<!cp )/dev/fs0|/dev/fs0(?! \"\$LOGD/fs0\.img\"\s*$)", "Zugriff auf den Flash (erlaubt nur: cp /dev/fs0 \"$LOGD/fs0.img\")"),
    # Eigenheiten des CIC (Auto-Test 1): diese Befehle fehlen, sind nicht belegt oder scheitern dort
    (r"(^|[|;&({]|\bthen|\bdo|\belse)\s*(head|tail|sed|grep|tr|cmp|cut|awk|expr|cat|date|rmdir|wc|dirname|basename|printf|command)\b", "Befehl auf dem CIC nicht belegt"),
    (r"\$\(\s*(head|tail|sed|grep|tr|cmp|cut|awk|expr|cat|date|wc|dirname|basename|printf|command)\b", "Befehl auf dem CIC nicht belegt"),
    (r"\$\{\w+[#%]+[^}\"]*\|", "ksh: | im Muster in Anfuehrungszeichen setzen"),
    (r"\bmkdir\s+-", "mkdir nur eine Ebene (kein -p)"),
    (r"\bmkdir\s+[^|;]*\$\{?T\b|\bmv\s[^|;]*\$\{?T\}?_|>>\s*\"?\$\{?T\b|\$T/", "/tmp ist RAM: keine Ordner, kein Umbenennen, kein Anhaengen"),
    (r">\s*/dev/fs0|of=/dev/fs0|(cp|mv|dd)\s+\S+\s+/dev/fs0", "Schreiben auf den Flash"),
    (r"\bslay\b", "Prozesse beenden"),
    (r"\bkill\s+-?\d*\s*\$?\(?\s*pidin", "Prozesse beenden"),
    (r"HmiMain", "HmiMain im Skript"),
    (r"codingtool\s+set", "Codieren"),
    (r"mount\s+-u", "Dateisystem beschreibbar machen"),
    (r"(cp|mv|rm|ln|>)\s*[^|;\n]*\s/mnt/(EFS|hbdebug|hbuser|share|nav)", "Schreiben in BMW-Bereiche"),
    (r"\brm\s+-rf?\s+/(\s|$)", "rm -rf /"),
    # Festplatte: nur der eigene Ordner, immer ueber $CA (= $HB/cicapps)
    (r"^\s*HB=(?!\$\{CA_HB:-/mnt/hbdebug\}\s*$)", "HB anders definiert"),
    (r"^\s*CA=(?!\$HB/cicapps\s*$)", "CA anders definiert"),
    (r"\$\{?HB\}?(?!/cicapps)(?![A-Za-z_])", "$HB ohne /cicapps"),
    (r"\brm\s+-[a-z]*r[a-z]*\s+(?!\"\$CA\"(\s|$|;)|\"\$CA/doom\"(\s|$|;))", "rm -r nur fuer \"$CA\" oder \"$CA/doom\""),
    (r"flashit|flashctl|\bdd\s", "Flashen/Rohschreiben"),
    (r"\bshutdown\b|\breboot\b", "Neustart"),
]
FORBIDDEN_FILES = [r"\.pem$", r"\.key$", r"\.p12$", r"\.pfx$", r"\.crt$", r"(^|/)fs0", r"(^|/)HmiMain$",
                   r"\.ifs$", r"\.img$", r"(^|/)id_[a-z0-9]+$", r"\.token$", r"\.ncd$"]


def read_ini(path: Path) -> dict:
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#") or "=" not in line:
            continue
        k, v = line.split("=", 1)
        out[k.strip()] = v.strip()
    return out


def stick_version() -> str:
    return STICK_VERSION_FILE.read_text(encoding="ascii").strip()


def load_apps() -> list:
    apps = []
    for aid in ORDER:
        ini = ROOT / "apps" / aid / "app.ini"
        d = read_ini(ini)
        if d.get("id") != aid:
            raise ValueError(f"{ini}: id passt nicht")
        apps.append({
            "id": aid,
            "name": d["name"],
            "version": d["version"],
            "stage": d.get("stage", "beta"),
            "needs": [n for n in d.get("needs", "").split(",") if n],
            "parked": d.get("parked", "0") == "1",
            "external": d.get("external", "0") == "1",
            "summary": d.get("summary", ""),
            "desc": d.get("desc", ""),
        })
        if not apps[-1]["summary"] or not apps[-1]["desc"]:
            raise ValueError(f"{ini}: summary/desc fehlt")
    extra = sorted(p.parent.name for p in (ROOT / "apps").glob("*/app.ini") if p.parent.name not in ORDER)
    if extra:
        raise ValueError("Apps ohne Eintrag in ORDER: " + ", ".join(extra))
    return apps


def build_catalog() -> dict:
    return {
        "schema": 1,
        "platform": "BMW CIC HIGH (QNX 6.3.2, SH4, 1280x480)",
        "stick_version": stick_version(),
        "deploy": "usb-stick",
        "apps": load_apps(),
    }


def catalog_text() -> str:
    return json.dumps(build_catalog(), ensure_ascii=False, indent=2) + "\n"


def elf_info(data: bytes) -> dict:
    """Kurzpruefung eines Programms: 32 Bit, little endian, Renesas SH (42), ausfuehrbar oder Bibliothek."""
    if len(data) < 52 or data[:4] != b"\x7fELF":
        return {"ok": False, "why": "kein ELF"}
    cls, endian = data[4], data[5]
    etype = int.from_bytes(data[16:18], "little")
    mach = int.from_bytes(data[18:20], "little")
    ok = cls == 1 and endian == 1 and mach == 42 and etype in (2, 3)
    why = "" if ok else f"class {cls} endian {endian} machine {mach} type {etype} (erwartet SH4 32 Bit LE)"
    return {"ok": ok, "why": why, "type": etype, "machine": mach}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_script(text: str) -> list:
    problems = []
    for line_no, line in enumerate(text.splitlines(), 1):
        code = re.sub(r"(^|\s)#.*$", "", line) # Kommentar nur am Wortanfang, nicht in ${x#muster}
        for pat, why in FORBIDDEN_SCRIPT:
            if re.search(pat, code):
                problems.append(f"Zeile {line_no}: {why}: {line.strip()}")
    return problems


def check_filename(name: str) -> str:
    for pat in FORBIDDEN_FILES:
        if re.search(pat, name, re.IGNORECASE):
            return f"verbotene Datei: {name}"
    if not re.fullmatch(r"[A-Za-z0-9_./-]+", name):
        return f"ungeeigneter Dateiname fuer FAT32: {name}"
    return ""
