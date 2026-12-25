// CIC App-Store: Katalog (cic-repo.json) + Vorschaubilder anzeigen, Auswahl treffen, Stick-ZIP bauen lassen.
"use strict";
const $ = (s) => document.querySelector(s);
const NEEDS = {
  speed: "Geschwindigkeit", rpm: "Drehzahl", coolant: "Kühlmittel", oil: "Öl", battery: "Batterie", fuel: "Tank",
  range: "Reichweite", gear: "Gang", lights: "Licht", doors: "Türen", front_pct: "Momentverteilung", power: "Leistung",
  torque: "Drehmoment", boost: "Ladedruck", intake: "Ansaugluft", load: "Last", egt: "Abgastemperatur", outside: "Außentemperatur",
  soot: "Ruß", ash: "Asche", regen_km: "km seit Regeneration", regen: "Regeneration", diag: "Diagnosezugang",
  odo: "Kilometerstand (optional)", position: "Position (optional)",
};
let catalog = null, previews = { apps: {} }, status = null;
const selected = new Set(JSON.parse(localStorage.getItem("cicstore.sel") || "null") || []);

function esc(s) { return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c])); }
function save() { localStorage.setItem("cicstore.sel", JSON.stringify([...selected])); }

function badges(a) {
  const b = [`<span class="badge">v${esc(a.version)}</span>`, `<span class="badge ${a.stage}">${a.stage === "alpha" ? "Alpha" : "Beta"}</span>`];
  if (a.parked) b.push('<span class="badge warn">Nur im Stand</span>');
  if (a.id === "xdrive") b.push('<span class="badge bad">Umschalten gesperrt</span>');
  if (a.id === "miniview" || a.external) b.push('<span class="badge warn">Experimentell</span>');
  if (a.id === "freedoom" && status && !status.freedoom) b.push('<span class="badge bad">Programm fehlt noch</span>');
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
  $("#build").disabled = selected.size === 0;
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
    <dt>Fahrzeugdaten im Weg A</dt><dd>${a.needs.length && a.needs.some((n) => !/optional/.test(NEEDS[n] || "")) ? "noch keine Quelle – Anzeige „--“" : "nicht nötig"}</dd>
    <dt>Im Auto getestet</dt><dd>nein</dd>
    <dt>Installation</dt><dd>keine – läuft vom Stick (Weg A)</dd>`;
  const t = $("#dtoggle");
  t.textContent = selected.has(a.id) ? "Aus Auswahl entfernen" : "Auswählen";
  t.onclick = () => { toggle(a.id); d.close(); };
  d.showModal();
}

function showStatus() {
  const c = [];
  if (status) {
    c.push(`<span class="chip">Stick v${esc(status.stick_version)}</span>`);
    c.push(status.cic_bin ? '<span class="chip ok">CIC-Programm bereit</span>' : '<span class="chip bad">App-Programm fürs Auto fehlt noch</span>');
    if (status.probe) c.push('<span class="chip ok">Test-Stick verfügbar</span>');
    c.push('<span class="chip warn">Im Auto: noch nicht getestet</span>');
  } else c.push('<span class="chip warn">Nur Ansicht (ohne Server)</span>');
  $("#status").innerHTML = c.join("");
  $("#honest").innerHTML = status && !status.cic_bin
    ? "Ehrlicher Stand: Alle Apps laufen in der PC-Vorschau (Bilder). Fürs Auto gibt es zuerst einen Test-Stick: Er prüft, ob selbst gebaute Programme auf dem CIC laufen. Erst danach entsteht der App-Stick. Fahrzeugdaten gibt es im Weg A noch nicht; Apps zeigen dort „--“."
    : "Ehrlicher Stand: Im Auto noch nicht getestet. Fahrzeugdaten gibt es im Weg A noch nicht; Apps zeigen dort „--“. Erst Test-Checkliste abarbeiten.";
}

async function build(notfall, probe) {
  const r = $("#result");
  $("#rtitle").textContent = probe ? "Test-Stick" : notfall ? "Notfall-Stick" : "Stick wird erstellt …";
  $("#rbody").innerHTML = "<p>Bitte warten …</p>";
  r.showModal();
  try {
    const res = await fetch("api/stick", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ apps: probe ? [] : [...selected], notfall: !!notfall, probe: !!probe }),
    });
    const j = await res.json();
    if (!res.ok) throw new Error(j.error || res.statusText);
    $("#rtitle").textContent = "Stick fertig";
    $("#rbody").innerHTML = `
      <p><a href="${esc(j.url)}" download><b>${esc(j.file)}</b></a> (${Math.round(j.size / 1024)} KB)</p>
      <p>Enthält: ${j.apps.length ? esc(j.apps.join(", ")) : j.mode === "probe" ? "Machbarkeitstest (Hallo + 15 s Testbild, Knopf nicht benutzen)" : "nur Notfall-Funktion"}</p>
      <p>Prüfsumme (SHA-256): <span class="mono">${esc(j.sha256)}</span></p>
      <ol><li>ZIP auf dem iPad in <b>Dateien</b> öffnen und entpacken.</li><li>Inhalt in die Wurzel eines FAT32-Sticks kopieren.</li>
      <li>Im Auto: Stand, CIC hochgefahren, Stick ins Handschuhfach.</li><li>Danach <code>CICAPPS/LOG/</code> zurückbringen.</li></ol>`;
  } catch (e) {
    $("#rtitle").textContent = "Stick nicht erstellt";
    $("#rbody").innerHTML = `<p class="err">${esc(e.message)}</p>`;
  }
}

async function init() {
  catalog = await (await fetch("cic-repo.json")).json();
  try { previews = await (await fetch("previews/index.json")).json(); } catch (e) { /* ohne Bilder */ }
  try { const s = await fetch("api/status"); if (s.ok) status = await s.json(); } catch (e) { status = null; }
  if (!localStorage.getItem("cicstore.sel")) catalog.apps.forEach((a) => selected.add(a.id));
  showStatus();
  render();
  $("#all").onclick = () => { catalog.apps.forEach((a) => selected.add(a.id)); save(); render(); };
  $("#none").onclick = () => { selected.clear(); save(); render(); };
  $("#build").onclick = () => build(false);
  $("#sos").onclick = () => build(true, false);
  $("#probe").onclick = () => build(false, true);
  $("#probe").disabled = !(status && status.probe);
  $("#dclose").onclick = () => $("#detail").close();
  $("#rclose").onclick = () => $("#result").close();
}
init();
