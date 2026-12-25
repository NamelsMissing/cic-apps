/* page_test.cjs URL: fuehrt das JavaScript von page.html mit nachgebautem Mini-DOM gegen einen laufenden Server aus. */
'use strict';
const url = new URL(process.argv[2]), fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '../apps/telefon/page.html'), 'utf8');
const js = html.match(/<script>([\s\S]*)<\/script>/)[1];
const ids = {};
function el(tag) {
  return { tag, kids: [], value: '', hidden: false, disabled: false, className: '', scrollTop: 0, scrollHeight: 0, _t: '',
    get textContent() { return this._t + this.kids.map(k => k.textContent).join(''); }, set textContent(v) { this._t = v; this.kids = []; },
    appendChild(k) { this.kids.push(k); return k; }, remove() {}, select() {}, setSelectionRange() {} };
}
for (const m of html.matchAll(/id="(\w+)"([^>]*)>/g)) { ids[m[1]] = el(m[1]); ids[m[1]].hidden = /\bhidden\b/.test(m[2]); }
const document = { getElementById: i => { if (!ids[i]) throw Error('id ' + i); return ids[i]; }, createElement: el,
  createTextNode: t => { const e = el('#text'); e._t = t; return e; }, body: el('body'), execCommand: () => true };
let cookie = '', replaced = false;
const location = { hash: url.hash, href: '' };
const history = { replaceState: () => { replaced = true; } };
async function fetch2(u, o = {}) {
  const h = Object.assign({ Cookie: cookie }, o.headers, o.method === 'POST' ? { Origin: url.origin } : {});
  const r = await fetch(url.origin + u, Object.assign({}, o, { headers: h }));
  const sc = r.headers.get('set-cookie');
  if (sc) cookie = sc.split(';')[0];
  return r;
}
new Function('document', 'location', 'history', 'navigator', 'fetch', js)(document, location, history, { language: 'de-DE' }, fetch2);
const wait = async (f, what) => { for (let i = 0; i < 400; i++) { if (f()) return; await new Promise(r => setTimeout(r, 25)); } throw Error('Zeit abgelaufen: ' + what); };
const must = (c, w) => { if (!c) throw Error(w); };
(async () => {
  await wait(() => !ids.ui.hidden, 'koppeln');
  must(replaced, 'Schluessel bleibt in der Adresszeile');
  must(ids.run.textContent === 'Ausführen', 'Sprache');
  ids.cmd.value = "echo äöü; head -c 20000 /dev/zero | tr '\\0' y; exit 4";
  ids.run.onclick();
  must(ids.run.disabled, 'waehrend des Befehls gesperrt');
  await wait(() => !ids.run.disabled, 'Befehl');
  const o = ids.out.textContent;
  must(o.includes('äöü') && o.split('y').length > 20000 && o.includes('Rückgabewert 4'), 'Ausgabe');
  ids.cmd.value = 'shutdown'; ids.run.onclick();
  await wait(() => ids.out.textContent.includes('blocked: restart'), 'Sperrliste');
  ids.cmd.value = 'sleep 20'; ids.run.onclick();
  await new Promise(r => setTimeout(r, 400));
  ids.stop.onclick();
  await wait(() => !ids.run.disabled, 'Abbrechen');
  ids.path.value = path.join(__dirname, 'page_test.cjs'); ids.get.onclick();
  await wait(() => location.href.startsWith('/dl/'), 'Datei');
  must((await (await fetch2(location.href)).text()).startsWith('/* page_test'), 'Dateiinhalt');
  ids.bye.onclick();
  await wait(() => ids.ui.hidden && !ids.msg.hidden, 'Trennen');
  console.log('Seite ok');
})().catch(e => { console.error('Seite: ' + e.message); process.exit(1); });
