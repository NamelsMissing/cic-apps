// CIC App-Store (statische Seite, z. B. GitHub Pages): Katalog + Vorschaubilder anzeigen, Auswahl treffen,
// Stick-ZIP mit stickbuilder.js direkt im Browser bauen. Kein Server, keine Daten verlassen den Browser.
"use strict";
const $ = (s) => document.querySelector(s);
const NEEDS = {
  speed: "Geschwindigkeit", rpm: "Drehzahl", coolant: "Kühlmittel", oil: "Öl", battery: "Batterie", fuel: "Tank",
  range: "Reichweite", gear: "Gang", lights: "Licht", doors: "Türen", front_pct: "Momentverteilung", power: "Leistung",
  torque: "Drehmoment", boost: "Ladedruck", intake: "Ansaugluft", load: "Last", egt: "Abgastemperatur", outside: "Außentemperatur",
  soot: "Ruß", ash: "Asche", regen_km: "km seit Regeneration", regen: "Regeneration", diag: "Diagnosezugang",
  odo: "Kilometerstand (optional)", position: "Position (optional)", acc: "Beschleunigung (sonst aus Tempo)",
};
let catalog = null, previews = { apps: {} }, bins = { files: {} };
let pics = []; // {name, data}
const selected = new Set(JSON.parse(localStorage.getItem("cicstore.sel") || "null") || []);

function esc(s) { return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c])); }
function save() { localStorage.setItem("cicstore.sel", JSON.stringify([...selected])); }
const haveApps = () => !!bins.files.cicapps;
const haveProbe = () => !!bins.files.probe;

function badges(a) {
  const b = [`<span class="badge">v${esc(a.version)}</span>`, `<span class="badge ${a.stage}">${a.stage === "alpha" ? "Alpha" : "Beta"}</span>`];
  if (a.parked) b.push('<span class="badge warn">Nur im Stand</span>');
  if (a.needs.includes("diag")) b.push('<span class="badge warn">braucht Diagnosezugang</span>');
  if (a.id === "miniview" || a.external) b.push('<span class="badge warn">Experimentell</span>');
  if (a.id === "doom") b.push('<span class="badge bad">noch nicht im Stick</span>');
  return b.join("");
}

function card(a) {
  const shots = previews.apps[a.id] || [];
  const el = document.createElement("article");
  el.className = "card" + (selected.has(a.id) ? " sel" : "");
  el.innerHTML = `
    ${shots[0] ? `<img class="shot" loading="lazy" src="previews/${esc(shots[0].thumb)}" alt="">` : ""}
    <div class="tick">✓</div>
    <div class="body">
      <img class="icon" src="previews/${esc(a.id)}/icon.png" alt="">
      <div><h3>${esc(a.name)}</h3><div class="badges">${badges(a)}</div><p>${esc(a.desc.split(". ")[0])}.</p></div>
    </div>`;
  el.querySelector(".tick").addEventListener("click", (e) => { e.stopPropagation(); toggle(a.id); });
  el.addEventListener("click", () => openDetail(a));
  return el;
}

function render() {
  const g = $("#grid");
  g.innerHTML = "";
  catalog.apps.forEach((a) => g.appendChild(card(a)));
  $("#count").textContent = `${selected.size} ${selected.size === 1 ? "App" : "Apps"} gewählt`;
  $("#build").disabled = selected.size === 0 || !haveApps();
  $("#build").title = haveApps() ? "" : "Das App-Programm für das CIC ist noch nicht gebaut – zuerst den Test-Stick nutzen.";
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
  const needs = a.needs.length ? a.needs.map((n) => NEEDS[n] || n).join(", ") : "keine Fahrzeugdaten";
  $("#dfacts").innerHTML = `
    <dt>Braucht</dt><dd>${esc(needs)}</dd>
    <dt>Im Auto getestet</dt><dd>nein</dd>
    <dt>Installation</dt><dd>keine – läuft vom Stick</dd>`;
  const t = $("#dtoggle");
  t.textContent = selected.has(a.id) ? "Aus Auswahl entfernen" : "Auswählen";
  t.onclick = () => { toggle(a.id); d.close(); };
  d.showModal();
}

function showStatus() {
  const c = [`<span class="chip">Stick v${esc(catalog.stick_version)}</span>`];
  c.push(haveApps() ? '<span class="chip ok">App-Stick bereit</span>' : '<span class="chip bad">App-Stick: Programm fehlt noch</span>');
  if (haveProbe()) c.push('<span class="chip ok">Test-Stick bereit</span>');
  c.push('<span class="chip warn">Im Auto: noch nicht getestet</span>');
  $("#status").innerHTML = c.join("");
  $("#honest").textContent = haveApps()
    ? "Stand: Im Auto noch nicht getestet. Fahrzeugdaten und Diagnose gibt es vom Stick aus noch nicht – Daten-Apps zeigen „--“."
    : "Stand: Alle Apps laufen in der PC-Vorschau (Bilder). Fürs Auto gibt es zuerst den Test-Stick (unten): Er prüft, ob selbst gebaute Programme auf dem CIC laufen. Danach folgt der App-Stick.";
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

async function build(mode) {
  const r = $("#result");
  const titles = { apps: "Stick wird erstellt …", probe: "Test-Stick", notfall: "Notfall-Stick", analyse: "Analyse-Stick", start: "Start-Stick", uninstall: "Deinstallations-Stick" };
  $("#rtitle").textContent = titles[mode];
  $("#rbody").innerHTML = "<p>Bitte warten …</p>";
  r.showModal();
  try {
    const binaries = {};
    const need = { apps: ["cicapps"], probe: ["probe"], analyse: ["probe"], notfall: ["cicapps", "probe"], uninstall: ["cicapps", "probe"], start: [] }[mode];
    for (const name of Object.keys(bins.files).filter((n) => need.includes(n))) {
      const b = await fetchBytes(`bin/${name}`);
      const h = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", b))).map((x) => x.toString(16).padStart(2, "0")).join("");
      if (h !== bins.files[name].sha256) throw new Error(`Prüfsumme von ${name} passt nicht – Seite neu laden.`);
      binaries[name] = b;
    }
    const res = await CicStick.build({
      mode, apps: [...selected], catalog,
      template: await fetchText("stick/copie_scr.tmpl.sh"),
      liesmich: await fetchText("stick/LIESMICH.tmpl.txt"),
      binaries,
      extra: pics.map((p) => ({ name: "CICAPPS/bilder/" + p.name, data: p.data })),
    });
    const url = URL.createObjectURL(new Blob([res.zip], { type: "application/zip" }));
    $("#rtitle").textContent = "Stick fertig";
    $("#rbody").innerHTML = `
      <p><a id="dl" href="${url}" download="${esc(res.name)}"><b>${esc(res.name)}</b></a> (${Math.round(res.zip.length / 1024)} KB)</p>
      <p>Enthält: ${res.apps.length ? esc(res.apps.join(", ")) + (res.apps.includes("bilder") && pics.length ? ` + ${pics.length} Bilder` : "") : { probe: "Machbarkeitstest (15 s Testbild, Drehknopf nicht benutzen)", notfall: "nur Notfall-Funktion", analyse: "Test + Flash-Kopie (privat, nicht teilen)", start: "Start der installierten Apps", uninstall: "Entfernt CIC Apps vom CIC" }[res.mode]}</p>
      <p>SHA-256: <span class="mono">${esc(res.sha256)}</span></p>
      <ol><li>ZIP öffnen und entpacken (iPad/iPhone: App „Dateien“).</li><li>Inhalt in die Wurzel eines FAT32-Sticks kopieren.</li>
      <li>Auto im Stand, CIC hochgefahren, Stick ins Handschuhfach.</li><li>Ordner <code>CICAPPS/LOG/</code> danach aufheben.</li></ol>`;
    $("#dl").click();
  } catch (e) {
    $("#rtitle").textContent = "Stick nicht erstellt";
    $("#rbody").innerHTML = `<p class="err">${esc(e.message)}</p>`;
  }
}

function showPics() {
  const kb = Math.round(pics.reduce((s, p) => s + p.data.length, 0) / 1024);
  $("#picinfo").textContent = pics.length ? `${pics.length} Bilder (${kb} KB): ${pics.map((p) => p.name).join(", ")}` : "keine Bilder gewählt";
}

async function init() {
  catalog = await (await fetch("cic-repo.json", { cache: "no-cache" })).json();
  try { previews = await (await fetch("previews/index.json")).json(); } catch (e) { /* ohne Bilder */ }
  try { bins = await (await fetch("bin/index.json", { cache: "no-cache" })).json(); } catch (e) { bins = { files: {} }; }
  if (!localStorage.getItem("cicstore.sel")) catalog.apps.forEach((a) => { if (a.id !== "doom") selected.add(a.id); });
  showStatus();
  render();
  $("#all").onclick = () => { catalog.apps.forEach((a) => selected.add(a.id)); save(); render(); };
  $("#none").onclick = () => { selected.clear(); save(); render(); };
  $("#build").onclick = () => build("apps");
  $("#probe").onclick = () => build("probe");
  $("#sos").onclick = () => build("notfall");
  $("#start").onclick = () => build("start");
  $("#uninst").onclick = () => { if (confirm("Dieser Stick entfernt CIC Apps samt Daten (Tankbuch, Fahrten …) vom CIC. Erstellen?")) build("uninstall"); };
  $("#pics").onchange = async (e) => {
    for (const f of e.target.files) {
      if (f.size > 8 * 1024 * 1024) { alert(`${f.name}: größer als 8 MB`); continue; }
      const data = new Uint8Array(await f.arrayBuffer());
      if (!(data[0] === 0x47 && data[1] === 0x49 && data[2] === 0x46)) { alert(`${f.name}: kein GIF`); continue; }
      let name = CicStick.safeName(f.name), k = 1;
      while (pics.some((p) => p.name === name)) name = name.replace(/(_\d+)?\.gif$/, `_${++k}.gif`);
      pics.push({ name, data });
    }
    e.target.value = "";
    showPics();
  };
  $("#picclear").onclick = () => { pics = []; showPics(); };
  showPics();
  $("#analyse").onclick = () => { if (confirm("Die Flash-Kopie enthält private Fahrzeugdaten (z. B. Fahrgestellnummer). Nicht weitergeben. Fortfahren?")) build("analyse"); };
  ["#probe", "#sos", "#analyse"].forEach((id) => { $(id).disabled = !haveProbe() && !haveApps(); });
  $("#dclose").onclick = () => $("#detail").close();
  $("#rclose").onclick = () => $("#result").close();
}
init();
