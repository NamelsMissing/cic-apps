#!/usr/bin/env node
// Baut ein Stick-ZIP mit docs/stickbuilder.js (wie die Webseite) - fuer Tests: node tools/stick_js_build.cjs MODE OUT.zip [apps]
"use strict";
const fs = require("fs");
const path = require("path");
const root = path.resolve(__dirname, "..");
const sb = require(path.join(root, "docs", "stickbuilder.js"));
const [mode, out, apps, bindir, lang] = process.argv.slice(2);
const site = path.join(root, "docs");
const bin = bindir || path.join(site, "bin");
const rd = (p) => (fs.existsSync(p) ? new Uint8Array(fs.readFileSync(p)) : undefined);
sb.build({
  mode,
  apps: (apps || "").split(",").filter(Boolean),
  catalog: JSON.parse(fs.readFileSync(path.join(root, "cic-repo.json"), "utf8")),
  template: fs.readFileSync(path.join(root, "stick", "copie_scr.tmpl.sh"), "utf8"),
  lang: lang || "en",
  readme: fs.readFileSync(path.join(root, "stick", lang === "de" ? "README.de.tmpl.txt" : "README.tmpl.txt"), "utf8"),
  binaries: { cicapps: rd(path.join(bin, "cicapps")), probe: rd(path.join(bin, "probe")), doom: rd(path.join(bin, "doom")) },
  wad: rd(path.join(bin, "freedoom1.wad")) ? { name: "freedoom1.wad", data: rd(path.join(bin, "freedoom1.wad")) } : undefined,
}).then((r) => {
  fs.writeFileSync(out, r.zip);
  console.log(JSON.stringify({ name: r.name, size: r.zip.length, apps: r.apps, sha256: r.sha256, mode: r.mode }));
}, (e) => { console.error(e.message); process.exit(1); });
