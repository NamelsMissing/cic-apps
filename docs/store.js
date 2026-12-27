// CIC Apps store (static page): shows the catalog and previews, builds the USB stick in the browser with
// stickbuilder.js. No server, nothing leaves the browser.
"use strict";
const $ = (s) => document.querySelector(s);
const NEEDS = {
  speed: "speed", rpm: "RPM", coolant: "coolant temperature", oil: "oil temperature", battery: "battery voltage", fuel: "fuel level",
  range: "range", gear: "gear", lights: "lights", doors: "doors", front_pct: "torque split", power: "power", torque: "torque",
  boost: "boost pressure", intake: "intake air", load: "engine load", egt: "exhaust temperature", outside: "outside temperature",
  soot: "soot load", ash: "ash", regen_km: "distance since regeneration", regen: "regeneration state", diag: "diagnostic connection",
  odo: "mileage (optional)", position: "position (optional)", acc: "acceleration (otherwise from speed)",
};
let catalog = null, previews = { apps: {} }, bins = { files: {} };
let pics = []; // {name, data}
const selected = new Set(JSON.parse(localStorage.getItem("cicstore.sel") || "null") || []);

function esc(s) { return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c])); }
function save() { localStorage.setItem("cicstore.sel", JSON.stringify([...selected])); }
// App downloads stay locked unless bin/index.json explicitly says "apps_locked": false (tools/build_store.py --release-apps).
const locked = () => bins.apps_locked !== false;
const LOCKED_MODES = ["apps", "start"];
const haveApps = () => !locked() && !!bins.files.cicapps;
const haveProbe = () => !!bins.files.probe;
const usesData = (a) => a.needs.some((n) => n !== "diag" && !/optional/.test(NEEDS[n] || ""));

function badges(a) {
  const b = [`<span class="badge">v${esc(a.version)}</span>`, `<span class="badge ${a.stage}">${a.stage === "alpha" ? "Alpha" : "Beta"}</span>`];
  if (a.parked) b.push('<span class="badge warn">Parked only</span>');
  if (a.needs.includes("diag")) b.push('<span class="badge warn">Needs diagnostics</span>');
  if (a.id === "miniview") b.push('<span class="badge warn">Experimental</span>');
  if (locked()) b.push('<span class="badge bad">Locked – not tested in a car</span>');
  else if (a.id === "doom") b.push('<span class="badge bad">Coming later</span>');
  return b.join("");
}

function card(a) {
  const shots = previews.apps[a.id] || [];
  const el = document.createElement("article");
  el.className = "card" + (!locked() && selected.has(a.id) ? " sel" : "");
  el.innerHTML = `
    ${shots[0] ? `<img class="shot" loading="lazy" src="previews/${esc(shots[0].thumb)}" alt="">` : ""}
    <div class="tick openonly" title="Select">✓</div>
    <div class="body">
      <img class="icon" src="previews/${esc(a.id)}/icon.png" alt="">
      <div><h3>${esc(a.name)}</h3><div class="badges">${badges(a)}</div><p>${esc(a.summary)}</p></div>
    </div>`;
  el.querySelector(".tick").addEventListener("click", (e) => { e.stopPropagation(); toggle(a.id); });
  el.addEventListener("click", () => openDetail(a));
  return el;
}

function render() {
  const g = $("#grid");
  g.innerHTML = "";
  catalog.apps.forEach((a) => g.appendChild(card(a)));
  $("#count").textContent = `${selected.size} ${selected.size === 1 ? "app" : "apps"} selected`;
  $("#build").disabled = selected.size === 0 || !haveApps();
  $("#build").title = haveApps() ? "" : "The app program for the car is not available yet – start with the Test stick below.";
}

function toggle(id) { selected.has(id) ? selected.delete(id) : selected.add(id); save(); render(); }

function openDetail(a) {
  const d = $("#detail");
  $("#dicon").src = `previews/${a.id}/icon.png`;
  $("#dname").textContent = a.name;
  $("#dbadges").innerHTML = badges(a);
  $("#dgallery").innerHTML = (previews.apps[a.id] || []).map((s) =>
    `<figure><img loading="lazy" src="previews/${esc(s.file)}" alt=""><figcaption>${esc(s.caption)}</figcaption></figure>`).join("");
  $("#ddesc").textContent = a.desc;
  const needs = a.needs.length ? a.needs.map((n) => NEEDS[n] || n).join(", ") : "no vehicle data";
  $("#dfacts").innerHTML = `
    <dt>Uses</dt><dd>${esc(needs)}</dd>
    ${usesData(a) ? "<dt>Vehicle data</dt><dd>read from the BMW interface, not yet confirmed in a car</dd>" : ""}
    <dt>Tested in a car</dt><dd>not yet</dd>`;
  const t = $("#dtoggle");
  t.textContent = selected.has(a.id) ? "Remove from selection" : "Select";
  t.onclick = () => { toggle(a.id); d.close(); };
  d.showModal();
}

function showStatus() {
  const c = [`<span class="chip">Stick v${esc(catalog.stick_version)}</span>`];
  c.push(locked() ? '<span class="chip bad">🔒 App downloads locked</span>'
    : haveApps() ? '<span class="chip ok">App stick ready</span>' : '<span class="chip bad">App stick: coming soon</span>');
  if (haveProbe()) c.push('<span class="chip">Test stick available</span>');
  c.push('<span class="chip warn">Apps not tested in a car yet</span>');
  $("#status").innerHTML = c.join("");
  $("#honest").textContent = haveApps()
    ? "Status: not tested in a car yet. Vehicle data is read from the BMW interface (not yet confirmed); diagnostics are not available yet."
    : "Status: all apps run in the PC preview – the pictures are real screenshots. The app stick follows once the test stick has " +
      "confirmed that self-built programs run on the CIC and the apps have been tested in a car.";
}

async function fetchBytes(url) {
  const r = await fetch(url, { cache: "no-cache" });
  if (!r.ok) throw new Error(`${url}: ${r.status}`);
  return new Uint8Array(await r.arrayBuffer());
}

async function fetchText(url) {
  const r = await fetch(url, { cache: "no-cache" });
  if (!r.ok) throw new Error(`${url}: ${r.status}`);
  return r.text();
}

const TITLES = { apps: "Building stick …", probe: "Test stick", notfall: "Emergency stick", analyse: "Analysis stick", start: "Start stick", uninstall: "Uninstall stick" };
const CONTENT = {
  probe: "15-second test image and a system report. Do not use the controller during the test.",
  notfall: "Gives screen and controller back to the BMW menu and clears the crash lock.",
  analyse: "Test plus a read-only copy of the CIC flash (private – do not share).",
  start: "Starts the apps installed on the CIC.",
  uninstall: "Removes CIC Apps and its data from the CIC.",
};

async function build(mode) {
  if (locked() && LOCKED_MODES.includes(mode)) { alert("App downloads are locked: the apps have not been tested in a car yet."); return; }
  const r = $("#result");
  $("#rtitle").textContent = TITLES[mode];
  $("#rbody").innerHTML = "<p>Please wait …</p>";
  r.showModal();
  try {
    const binaries = {};
    const need = { apps: ["cicapps"], probe: ["probe"], analyse: ["probe"], notfall: ["cicapps", "probe"], uninstall: ["cicapps", "probe"], start: [] }[mode];
    for (const name of Object.keys(bins.files).filter((n) => need.includes(n))) {
      const b = await fetchBytes(`bin/${name}`);
      const h = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", b))).map((x) => x.toString(16).padStart(2, "0")).join("");
      if (h !== bins.files[name].sha256) throw new Error(`Checksum of ${name} does not match – please reload the page.`);
      binaries[name] = b;
    }
    const res = await CicStick.build({
      mode, apps: [...selected], catalog,
      template: await fetchText("stick/copie_scr.tmpl.sh"),
      lang: $("#lang").value,
      readme: await fetchText($("#lang").value === "de" ? "stick/README.de.tmpl.txt" : "stick/README.tmpl.txt"),
      binaries,
      extra: pics.map((p) => ({ name: "CICAPPS/bilder/" + p.name, data: p.data })),
    });
    const url = URL.createObjectURL(new Blob([res.zip], { type: "application/zip" }));
    const names = res.apps.map((id) => (catalog.apps.find((a) => a.id === id) || { name: id }).name);
    $("#rtitle").textContent = "Stick ready";
    $("#rbody").innerHTML = `
      <p><a id="dl" href="${url}" download="${esc(res.name)}"><b>${esc(res.name)}</b></a> (${Math.round(res.zip.length / 1024)} KB)</p>
      <p>Contains: ${res.apps.length ? esc(names.join(", ")) + (res.apps.includes("bilder") && pics.length ? ` + ${pics.length} pictures` : "") : esc(CONTENT[res.mode])}</p>
      <p>SHA-256: <span class="mono">${esc(res.sha256)}</span></p>
      <ol><li>Extract the ZIP (iPhone/iPad: Files app, tap the ZIP).</li>
      <li>Copy <code>copie_scr.sh</code> and the folder <code>CICAPPS</code> to the root of a FAT32 stick.</li>
      <li>Car parked, CIC fully started: plug the stick into the glovebox USB port.</li>
      <li>Keep the folder <code>CICAPPS/LOG</code> afterwards for troubleshooting.</li></ol>
      <p>Car language: <b>${$("#lang").value === "de" ? "Deutsch" : "English"}</b></p>
      <p class="note">The stick also contains a README.TXT with these steps.</p>`;
    $("#dl").click();
  } catch (e) {
    $("#rtitle").textContent = "Stick not built";
    $("#rbody").innerHTML = `<p class="err">${esc(e.message)}</p>`;
  }
}

function showPics() {
  const kb = Math.round(pics.reduce((s, p) => s + p.data.length, 0) / 1024);
  $("#picinfo").textContent = pics.length ? `${pics.length} pictures (${kb} KB): ${pics.map((p) => p.name).join(", ")}` : "no pictures added";
}

async function init() {
  catalog = await (await fetch("cic-repo.json", { cache: "no-cache" })).json();
  try { previews = await (await fetch("previews/index.json")).json(); } catch (e) { /* without pictures */ }
  try { bins = await (await fetch("bin/index.json", { cache: "no-cache" })).json(); } catch (e) { bins = { files: {} }; }
  if (!localStorage.getItem("cicstore.sel")) catalog.apps.forEach((a) => { if (a.id !== "doom") selected.add(a.id); });
  document.body.classList.toggle("locked", locked());
  showStatus();
  render();
  $("#lang").value = localStorage.getItem("cicstore.lang") || ((navigator.language || "").startsWith("de") ? "de" : "en");
  $("#lang").onchange = () => localStorage.setItem("cicstore.lang", $("#lang").value);
  $("#all").onclick = () => { catalog.apps.forEach((a) => selected.add(a.id)); save(); render(); };
  $("#none").onclick = () => { selected.clear(); save(); render(); };
  $("#build").onclick = () => build("apps");
  $("#probe").onclick = () => { if (confirm("This stick has only been tested in one car so far. Use it at your own risk, parked only. Build it?")) build("probe"); };
  $("#sos").onclick = () => build("notfall");
  $("#start").onclick = () => build("start");
  $("#uninst").onclick = () => { if (confirm("This stick removes CIC Apps and all its data (fuel log, trips, settings) from the CIC. Build it?")) build("uninstall"); };
  $("#analyse").onclick = () => { if (confirm("This stick has only been tested in one car so far: use it at your own risk, parked only. The flash copy contains private vehicle data such as the VIN. Do not share it. Continue?")) build("analyse"); };
  $("#pics").onchange = async (e) => {
    for (const f of e.target.files) {
      if (f.size > 8 * 1024 * 1024) { alert(`${f.name}: larger than 8 MB`); continue; }
      const data = new Uint8Array(await f.arrayBuffer());
      if (!(data[0] === 0x47 && data[1] === 0x49 && data[2] === 0x46)) { alert(`${f.name}: not a GIF file`); continue; }
      let name = CicStick.safeName(f.name), k = 1;
      while (pics.some((p) => p.name === name)) name = name.replace(/(_\d+)?\.gif$/, `_${++k}.gif`);
      pics.push({ name, data });
    }
    e.target.value = "";
    showPics();
  };
  $("#picclear").onclick = () => { pics = []; showPics(); };
  showPics();
  ["#probe", "#sos", "#analyse"].forEach((id) => { $(id).disabled = !haveProbe() && !haveApps(); });
  $("#start").disabled = locked();
  $("#dclose").onclick = () => $("#detail").close();
  $("#rclose").onclick = () => $("#result").close();
}
init();
