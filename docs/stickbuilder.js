/* stickbuilder.js: baut ein CIC-Apps-Stick-ZIP komplett im Browser (oder in Node fuer Tests).
 * Gleiches Ergebnis wie tools/stick_build.py: copie_scr.sh (kodiert), CICAPPS/bin/<programm>, MANIFEST.TXT,
 * README.TXT, SHA256.TXT, leere Ordner LOG/ und data/. ZIP ohne Kompression (Methode "stored"). */
(function (root) {
  "use strict";

  // Kodierung von copie_scr.sh: XOR mit dem unteren Byte eines 32-Bit-Zustands (siehe tools/cicenc.py)
  function encode(bytes) {
    var out = new Uint8Array(bytes.length), s = 0x001BE3AC, i, rot, add;
    for (i = 0; i < bytes.length; i++) {
      rot = ((s >>> 1) | (s << 31)) >>> 0;
      add = (rot + ((rot >>> 16) & 0xFF)) >>> 0;
      s = (add - (((add >>> 8) & 0xFF) << 16)) >>> 0;
      out[i] = bytes[i] ^ (s & 0xFF);
    }
    return out;
  }

  var CRC = (function () {
    var t = new Uint32Array(256), n, c, k;
    for (n = 0; n < 256; n++) {
      c = n;
      for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1;
      t[n] = c >>> 0;
    }
    return t;
  })();

  function crc32(b) {
    var c = 0xFFFFFFFF, i;
    for (i = 0; i < b.length; i++) c = CRC[(c ^ b[i]) & 0xFF] ^ (c >>> 8);
    return (c ^ 0xFFFFFFFF) >>> 0;
  }

  var utf8 = function (s) { return new TextEncoder().encode(s); };

  // ZIP (stored). entries: [{name, data: Uint8Array}] ; Ordner: name endet auf "/" und data leer
  function zip(entries) {
    var DOSDATE = ((2026 - 1980) << 9) | (1 << 5) | 1, parts = [], central = [], off = 0, i;
    function u16(v) { return [v & 0xFF, (v >>> 8) & 0xFF]; }
    function u32(v) { return [v & 0xFF, (v >>> 8) & 0xFF, (v >>> 16) & 0xFF, (v >>> 24) & 0xFF]; }
    for (i = 0; i < entries.length; i++) {
      var e = entries[i], name = utf8(e.name), data = e.data || new Uint8Array(0), crc = crc32(data), dir = /\/$/.test(e.name);
      var lh = [].concat(u32(0x04034B50), u16(20), u16(0x0800), u16(0), u16(0), u16(DOSDATE), u32(crc), u32(data.length),
        u32(data.length), u16(name.length), u16(0));
      parts.push(new Uint8Array(lh), name, data);
      central.push(new Uint8Array([].concat(u32(0x02014B50), u16(0x031E), u16(20), u16(0x0800), u16(0), u16(0), u16(DOSDATE),
        u32(crc), u32(data.length), u32(data.length), u16(name.length), u16(0), u16(0), u16(0), u16(0),
        u32(dir ? (0x41ED0000 | 0x10) >>> 0 : 0x81A40000 >>> 0), u32(off))), name);
      off += lh.length + name.length + data.length;
    }
    var csize = 0;
    central.forEach(function (c) { csize += c.length; });
    var end = new Uint8Array([].concat(u32(0x06054B50), u16(0), u16(0), u16(entries.length), u16(entries.length),
      u32(csize), u32(off), u16(0)));
    var all = parts.concat(central, [end]), len = 0, pos = 0, res;
    all.forEach(function (p) { len += p.length; });
    res = new Uint8Array(len);
    all.forEach(function (p) { res.set(p, pos); pos += p.length; });
    return res;
  }

  function hex(buf) {
    return Array.prototype.map.call(new Uint8Array(buf), function (x) { return ("0" + x.toString(16)).slice(-2); }).join("");
  }

  function sha256(data) { return root.crypto.subtle.digest("SHA-256", data).then(hex); }

  function isSh4Elf(b) {
    return b.length >= 52 && b[0] === 0x7F && b[1] === 0x45 && b[2] === 0x4C && b[3] === 0x46 && b[4] === 1 && b[5] === 1 &&
      (b[18] | (b[19] << 8)) === 42 && [2, 3].indexOf(b[16] | (b[17] << 8)) >= 0;
  }

  function pad2(n) { return (n < 10 ? "0" : "") + n; }

  var MODES = ["apps", "start", "probe", "analyse", "notfall", "uninstall"];
  var MODE_TEXT = { start: "start stick (starts the apps installed on the CIC)", probe: "test stick (15 s test image)",
    analyse: "analysis stick (test + read-only copy of the CIC flash)", notfall: "emergency stick",
    uninstall: "uninstall stick (removes CIC Apps from the CIC)" };
  var MODE_NAME = { apps: "app stick", start: "start stick", probe: "test stick", analyse: "analysis stick",
    notfall: "emergency stick", uninstall: "uninstall stick" };
  var MODE_TEXT_DE = { start: "Start-Stick (startet die installierten Apps)", probe: "Test-Stick (15 s Testbild)",
    analyse: "Analyse-Stick (Test + Kopie des CIC-Flash, nur lesen)", notfall: "Notfall-Stick",
    uninstall: "Deinstallations-Stick (entfernt CIC Apps vom CIC)" };
  var MODE_NAME_DE = { apps: "App-Stick", start: "Start-Stick", probe: "Test-Stick", analyse: "Analyse-Stick",
    notfall: "Notfall-Stick", uninstall: "Deinstallations-Stick" };
  var TAG = { probe: "test", analyse: "analysis", notfall: "emergency", start: "start", uninstall: "uninstall" };

  /* opts: {mode, apps: [ids], catalog, template, readme, binaries: {cicapps?, probe?, doom?}, wad?: {name, data}}
   * -> Promise({zip, name, apps, sha256, mode}) - gleiches Ergebnis wie tools/stick_build.py */
  function build(opts) {
    var cat = opts.catalog, byId = {}, order = [], mode = opts.mode, chosen = [], files = [], version = cat.stick_version;
    var bins = opts.binaries || {}, prog = null, lang = opts.lang === "de" ? "de" : "en";
    cat.apps.forEach(function (a) { byId[a.id] = a; order.push(a.id); });
    if (MODES.indexOf(mode) < 0) return Promise.reject(new Error("Unknown stick type."));
    if (mode === "apps") {
      var sel = (opts.apps || []).filter(function (id) { return byId[id]; });
      chosen = sel.filter(function (id) { return id !== "doom"; });
      if (sel.indexOf("doom") >= 0 && bins.doom && opts.wad) chosen.push("doom");
      if (!chosen.length) return Promise.reject(new Error("No app selected."));
      prog = "cicapps";
    } else if (mode === "probe" || mode === "analyse") prog = "probe";
    else if (mode === "notfall" || mode === "uninstall") prog = bins.cicapps ? "cicapps" : bins.probe ? "probe" : null;
    if (prog) {
      if (!bins[prog]) return Promise.reject(new Error("The program “" + prog + "” is not available yet."));
      if (!isSh4Elf(bins[prog])) return Promise.reject(new Error("“" + prog + "” is not an SH4 program."));
      files.push({ name: "CICAPPS/bin/" + prog, data: bins[prog] });
    } else if (mode === "notfall") return Promise.reject(new Error("The emergency stick needs a program."));
    if (chosen.indexOf("doom") >= 0) {
      if (!isSh4Elf(bins.doom)) return Promise.reject(new Error("“doom” is not an SH4 program."));
      files.push({ name: "CICAPPS/bin/doom", data: bins.doom }, { name: "CICAPPS/doom/" + opts.wad.name, data: opts.wad.data });
    }
    var script = opts.template.split("@VERSION@").join(version).split("@MODE@").join(mode);
    var d = new Date(), built = d.getFullYear() + "-" + pad2(d.getMonth() + 1) + "-" + pad2(d.getDate()) + " " + pad2(d.getHours()) + ":" + pad2(d.getMinutes());
    var manifest = ["stick=" + version, "mode=" + mode, "lang=" + lang, "built=" + built];
    chosen = order.filter(function (id) { return chosen.indexOf(id) >= 0; });
    if (mode === "apps") {
      cat.apps.forEach(function (a) { if (a.id !== "doom") manifest.push("has=" + a.id + "|" + a.version); });
      if (chosen.indexOf("doom") >= 0) manifest.push("has=doom|" + byId.doom.version);
      chosen.forEach(function (id) { manifest.push("app=" + id + "|" + byId[id].version); });
    }
    var names = chosen.length ? chosen.map(function (id) { return byId[id].name; }).join(", ") : (lang === "de" ? MODE_TEXT_DE : MODE_TEXT)[mode];
    var readme = opts.readme.split("{version}").join(version).split("{mode}").join((lang === "de" ? MODE_NAME_DE : MODE_NAME)[mode]).split("{apps}").join(names);
    (opts.extra || []).forEach(function (f) {
      if (mode === "apps" && chosen.indexOf("bilder") >= 0 && /^CICAPPS\/bilder\/[A-Za-z0-9_.-]+\.gif$/.test(f.name)) files.push(f);
    });
    files.push({ name: "copie_scr.sh", data: encode(utf8(script)) });
    files.push({ name: "CICAPPS/MANIFEST.TXT", data: utf8(manifest.join("\n") + "\n") });
    files.push({ name: "CICAPPS/README.TXT", data: utf8(readme) });
    files.sort(function (a, b) { return a.name < b.name ? -1 : 1; });
    return Promise.all(files.map(function (f) { return sha256(f.data); })).then(function (sums) {
      var lines = files.map(function (f, i) { return sums[i] + "  " + f.name + "\n"; }).join("");
      var all = files.concat([{ name: "CICAPPS/SHA256.TXT", data: utf8(lines) }]);
      all.sort(function (a, b) { return a.name < b.name ? -1 : 1; });
      all.push({ name: "CICAPPS/LOG/", data: null }, { name: "CICAPPS/data/", data: null });
      var z = zip(all), tag = mode === "apps" ? chosen.length + "apps" : TAG[mode];
      return sha256(z).then(function (h) {
        return { zip: z, name: "cicapps-" + version + "-" + tag + ".zip", apps: chosen, sha256: h, mode: mode };
      });
    });
  }

  // Dateiname fuer FAT32 und das Startskript: nur A-Z a-z 0-9 _ . -
  function safeName(n) {
    var base = String(n).replace(/\.[^.]*$/, "").normalize("NFKD").replace(/[\u0300-\u036f]/g, "").replace(/[^A-Za-z0-9_-]+/g, "_").replace(/^_+|_+$/g, "");
    return (base || "picture").slice(0, 40) + ".gif";
  }

  var api = { encode: encode, crc32: crc32, zip: zip, build: build, isSh4Elf: isSh4Elf, safeName: safeName };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.CicStick = api;
})(typeof globalThis !== "undefined" ? globalThis : this);
