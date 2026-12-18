#pragma once

#include <array>
#include <string_view>

inline constexpr std::array<std::string_view, 5> SPAWN_MAP_TEMPLATE = {
R"TPL(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Chest spawns</title>
<style>
:root {
  color-scheme: light;
  --bg: #f6f5f2; --panel: #ffffff; --fg: #191919; --muted: #666666; --line: #e3e1dc;
  --ground: #8f8b83; --spot: #257de0; --portal: #f47230; --axis: #b9b6af; --mine: #e24d8b; --pin: #f2a600;
}
@media (prefers-color-scheme: dark) {
  :root {
    color-scheme: dark;
    --bg: #141414; --panel: #1f1f1f; --fg: #efefef; --muted: #9c9c9c; --line: #333333;
    --ground: #8a867e; --spot: #338ced; --portal: #e76624; --axis: #555555; --mine: #ee7fac; --pin: #d28e05;
  }
}
* { box-sizing: border-box; }
body { margin: 0; background: var(--bg); color: var(--fg); font: 15px/1.45 system-ui, -apple-system, "Segoe UI", sans-serif; }
main { max-width: 1000px; margin: 0 auto; padding: 24px 16px 40px; display: flex; flex-direction: column; gap: 20px; }
h1 { font: 400 30px/1.2 Georgia, "Times New Roman", serif; margin: 0; }
.lede { color: var(--muted); margin: 0; }
.card { background: var(--panel); border: 1px solid var(--line); border-radius: 10px; padding: 20px; }
.card h2 { font-size: 17px; font-weight: 600; margin: 0 0 4px; }
details.card > summary { cursor: pointer; font-size: 17px; font-weight: 600; list-style: none; display: flex; align-items: center; gap: 8px; }
details.card > summary::-webkit-details-marker { display: none; }
details.card > summary::before { content: "\25B8"; color: var(--muted); font-size: 13px; transition: transform .15s; }
details.card[open] > summary::before { transform: rotate(90deg); }
details.card > summary .count { color: var(--muted); font-weight: 400; font-size: 14px; }
details.card[open] > summary { margin-bottom: 6px; }
.note { color: var(--muted); font-size: 13px; margin: 0 0 10px; }
.mapbox { position: relative; }
.mapbox svg { display: block; width: 100%; height: auto; margin: 0 auto; }
.mapbox.editing svg { cursor: crosshair; touch-action: none; }
.controls { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin: 0 0 10px; font-size: 13px; }
.controls select { font: inherit; }
.mapbox circle.spot { cursor: pointer; }
.controls button { font: inherit; color: var(--fg); background: var(--bg); border: 1px solid var(--line); border-radius: 6px; padding: 4px 10px; cursor: pointer; }
.controls button.on { background: var(--mine); border-color: var(--mine); color: #fff; }
.controls button.on.pinmode { background: var(--pin); border-color: var(--pin); }
.controls button:disabled { opacity: .5; cursor: default; }
.controls .hint { color: var(--muted); }
.axis { fill: var(--muted); font-size: 11px; }
.axisline { stroke: var(--axis); }
.pct { fill: var(--fg); font-size: 12px; font-variant-numeric: tabular-nums; pointer-events: none; paint-order: stroke; stroke: var(--panel); stroke-width: 3px; }
.exit { fill: var(--fg); font-size: 13px; font-weight: 600; pointer-events: none; paint-order: stroke; stroke: var(--panel); stroke-width: 4px; stroke-linejoin: round; }
.pinlabel { fill: var(--fg); font-size: 12px; font-style: italic; pointer-events: none; paint-order: stroke; stroke: var(--panel); stroke-width: 4px; stroke-linejoin: round; }
.mapname { text-align: center; margin-top: 8px; }
.mapname p { margin: 0; }
.mapname .name { font: 400 28px/1.2 Georgia, "Times New Roman", serif; }
.mapname .kind { color: var(--muted); font-size: 13px; margin-top: 4px; }
.mapname .count { font-size: 15px; margin-top: 2px; font-variant-numeric: tabular-nums; }
.tip { position: absolute; pointer-events: none; background: var(--panel); border: 1px solid var(--line); box-shadow: 0 4px 14px rgba(0,0,0,.18); border-radius: 8px; padding: 8px 10px; font-size: 12px; font-variant-numeric: tabular-nums; white-space: nowrap; }
.tip b { display: block; margin-bottom: 2px; }
.legend { display: flex; flex-wrap: wrap; gap: 16px; font-size: 12px; color: var(--muted); margin-top: 12px; align-items: center; }
.legend svg { vertical-align: middle; }
.tablewrap { overflow-x: auto; }
table { border-collapse: collapse; width: 100%; font-variant-numeric: tabular-nums; }
th, td { text-align: right; padding: 5px 8px; border-bottom: 1px solid var(--line); }
th:first-child, td:first-child, th.text, td.text { text-align: left; }
#types th:nth-child(3) { width: 45%; }
th { color: var(--muted); font-weight: 600; font-size: 12px; cursor: pointer; user-select: none; white-space: nowrap; }
th[data-dir="asc"]::after { content: " \25B4"; }
th[data-dir="desc"]::after { content: " \25BE"; }
textarea { width: 100%; min-height: 110px; resize: vertical; font: inherit; color: var(--fg); background: var(--bg); border: 1px solid var(--line); border-radius: 8px; padding: 10px; }
footer { color: var(--muted); font-size: 12px; }
</style>
</head>
<body>
<main>
  <h1 id="title"></h1>
  <p class="lede" id="lede"></p>
  <section class="card">
    <h2 id="maptitle"></h2>
    <p class="note">The grey shape is the map's walkable ground, taken from the game; north is up. Exit names come from the world map, and are confirmed once you walk through them with the logger loaded. Chests within 800 units of each other count as one spot. Bigger, darker circles mean a chest was there in more runs. Point at a circle or portal for details; click a circle to list what dropped there.</p>
    <div class="controls">
      <label id="modewrap">Show <select id="modepick"><option value="all">All runs</option><option value="nm">Normal mode only</option><option value="hm">Hard mode only</option></select></label>
      <button type="button" id="drawbtn">Draw my route</button>
      <button type="button" id="undobtn">Undo</button>
      <button type="button" id="clearbtn">Clear route</button>
      <button type="button" id="pinbtn">Add notes on the map</button>
      <span class="hint" id="hint"></span>
    </div>
    <div class="mapbox" id="map"></div>
    <div class="mapname"><p class="name" id="mapname"></p><p class="kind" id="mapkind"></p><p class="count" id="mapcount"></p></div>
    <div class="legend">
      <span><svg width="14" height="14"><circle cx="7" cy="7" r="3" style="fill: var(--fg); fill-opacity: .55"></circle></svg> One chest</span>
      <span><svg width="30" height="20"><circle cx="10" cy="10" r="6" style="fill: var(--spot); fill-opacity: .3"></circle><circle cx="22" cy="10" r="8" style="fill: var(--spot); fill-opacity: .95"></circle></svg> Spot: low &rarr; high chance (% of runs on the label)</span>
      <span><svg width="14" height="14"><path d="M7,1L13,7L7,13L1,7Z" style="fill: var(--portal)"></path></svg> Exit portal</span>
      <span><svg width="26" height="10"><path d="M1,5H25" style="stroke: var(--mine); stroke-width: 5; stroke-linecap: round; stroke-opacity: .8"></path></svg> My route</span>
      <span><svg width="14" height="14"><circle cx="7" cy="7" r="5" style="fill: var(--pin); stroke: var(--panel); stroke-width: 2"></circle></svg> My notes</span>
    </div>
  </section>
  <details class="card">
    <summary>Normal mode vs hard mode</summary>
    <p class="note" id="modenote">Per run and per chest, so the two modes compare fairly even with different numbers of runs. Only opened chests are logged.</p>
    <div class="tablewrap">
      <table id="modes">
        <thead><tr><th class="text">Measure</th><th>Normal mode</th><th>Hard mode</th><th>Hard vs normal</th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </details>
  <section class="card">
    <h2>My notes</h2>
    <p class="note" id="notesnote">Anything you want to remember about this map. Saved in this browser as you type, like your route and map notes. To send the map to someone, or keep a backup, save a copy: your route, map notes and this text are stored inside that file.</p>
    <textarea id="freenotes" placeholder="e.g. take the north loop first, skip the Scar side in HM..."></textarea>
    <div class="controls" style="margin: 10px 0 0"><button type="button" id="sharebtn">Save a copy to share</button><span class="hint" id="sharehint"></span></div>
  </section>
  <details class="card" open>
    <summary>Drops by item type <span class="count" id="typecount"></span></summary>
    <p class="note">Share = items of that type &divide; all items from chests here. Gold % = how many of that type were gold. Click a column to sort.</p>
    <div class="tablewrap">
      <table id="types">
        <thead><tr><th class="text" data-key="type">Type</th><th data-key="drops">Drops</th><th data-key="rate">Share %</th><th data-key="golds">Golds</th><th data-key="purples">Purples</th><th data-key="goldrate">Gold %</th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </details>
  <details class="card">
    <summary>Skins and their drop rate <span class="count" id="skincount"></span></summary>
    <p class="note">Every item that came out of a chest on this map. When several skins share a name, the skin is added in brackets, with the names used on the Guild Wars wiki; a skin without a name yet shows its number, and you can name it in maps\skin_names.csv. Drop rate = drops of that skin &divide; all items from chests here (each player opening a chest gets one item). Click a column to sort.</p>
    <div class="tablewrap">
      <table id="skins">
        <thead><tr><th class="text" data-key="name">Skin</th><th class="text" data-key="type">Type</th><th data-key="drops">Drops</th><th data-key="rate">Drop rate %</th><th data-key="golds">Golds</th><th data-key="purples">Purples</th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </details>
  <details class="card">
    <summary>Spots, most frequent first <span class="count" id="spotcount"></span></summary>
    <p class="note">Chance = runs with a chest at that spot &divide; all runs logged on this map. Only opened chests are logged, so a spot you skipped counts as empty. Click a column to sort.</p>
    <div class="tablewrap">
      <table id="spots">
        <thead><tr><th class="text" data-key="spot">Spot</th><th data-key="x">X</th><th data-key="y">Y</th><th data-key="runs_with">Runs with a chest</th><th data-key="chance">Chance %</th><th data-key="items">Items</th><th data-key="golds">Golds</th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </details>
  <details class="card" id="dropcard">
    <summary>Drops by location <span class="count" id="dropcount"></span></summary>
    <p class="note">Every item with the coordinates of the chest it came out of. Pick a spot here, or click its circle on the map. Click a column to sort.</p>
    <div class="controls"><label>Spot <select id="spotpick"></select></label></div>
    <div class="tablewrap">
      <table id="drops">
        <thead><tr><th class="text" data-key="spot">Spot</th><th data-key="x">Chest X</th><th data-key="y">Chest Y</th><th class="text" data-key="name">Item</th><th class="text" data-key="type">Type</th><th class="text" data-key="rarity">Rarity</th><th class="text" data-key="req">Requirement</th><th class="text" data-key="mode">Mode</th><th class="text" data-key="run">Run</th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </details>
  <footer id="footer"></footer>
</main>
<script>
const SHARED = null;
const SOURCE = '<!DOCTYPE html>\n' + document.documentElement.outerHTML;
const D = __DATA__;
const PORTALS = (D.map.portals || []).map(([x, y]) => {
  const e = D.exits.find((e) => Math.hypot(e[0] - x, e[1] - y) < 300);
  return [x, y, e ? e[2] : null, e ? !!e[3] : false];
}).concat(D.exits
  .filter((e) => !e[3] && !(D.map.portals || []).some(([x, y]) => Math.hypot(e[0] - x, e[1] - y) < 300))
  .map((e) => [e[0], e[1], e[2], false, true]));
const SVGNS = 'http://www.w3.org/2000/svg';
const RADIUS = 800;

const isHard = (c) => c[5] === 1;
let shownChests = D.chests, runs = 0, spots = [], skins = [], types = [], totalItems = 0;
function build(mode) {
  const keep = (hm) => mode === 'all' || (mode === 'hm') === !!hm;
  shownChests = D.chests.filter((c) => keep(isHard(c)));
  runs = new Set(shownChests.map((c) => c[0])).size;
  spots = [];
  for (const c of shownChests) {
    const [run, x, y, items, golds] = c;
    let s = spots.find((s) => Math.hypot(s.sx / s.n - x, s.sy / s.n - y) < RADIUS);
    if (!s) { s = {sx: 0, sy: 0, n: 0, runs: new Set(), chests: [], items: 0, golds: 0}; spots.push(s); }
    s.chests.push(c);
    s.sx += x; s.sy += y; s.n += 1; s.runs.add(run); s.items += items; s.golds += golds;
  }
  spots.sort((a, b) => b.runs.size - a.runs.size || b.golds - a.golds);
  spots.forEach((s, i) => {
    s.spot = 'S' + (i + 1);
    s.order = i;
    s.x = Math.round(s.sx / s.n);
    s.y = Math.round(s.sy / s.n);
    s.runs_with = s.runs.size;
    s.chance = runs ? Math.round(1000 * s.runs_with / runs) / 10 : 0;
  });
  const byName = new Map(), byType = new Map();
  for (const [name, type, drops, golds, purples, hm] of D.items || []) {
    if (!keep(hm)) continue;
    const k = byName.get(name) || {name, type, drops: 0, golds: 0, purples: 0};
    k.drops += drops; k.golds += golds; k.purples += purples;
    byName.set(name, k);
    const t = byType.get(type) || {type, drops: 0, golds: 0, purples: 0};
    t.drops += drops; t.golds += golds; t.purples += purples;
    byType.set(type, t);
  }
  skins = [...byName.values()];
  totalItems = skins.reduce((a, k) => a + k.drops, 0);
  types = [...byType.values()];
  for (const k of [...skins, ...types]) k.rate = Math.round(1000 * k.drops / totalItems) / 10;
  const topRate = Math.max(...types.map((t) => t.rate));
  for (const t of types) {
    t.goldrate = Math.round(1000 * t.golds / t.drops) / 10;
    t.bar = 85 * t.rate / topRate;
  }
}
build('all');

const text = (id, value) => { document.getElementById(id).textContent = value; };
text('title', D.name + ' chest spawns');
document.title = D.name + ' chest spawns';
text('maptitle', D.name + ': chest spots by chance of a chest per run');
text('mapname', D.name);
text('mapkind', D.kind);
const modeWord = {all: '', nm: ' in normal mode', hm: ' in hard mode'};
function describe(mode) {
  text('lede', shownChests.length
    ? `${shownChests.length} chests over ${runs} runs${modeWord[mode]} landed on ${spots.length} spots. The most frequent spot had a chest in ${spots[0].chance}% of runs.`
    : D.chests.length ? `No chests logged${modeWord[mode]} on this map yet.` : 'No chests logged on this map yet. Run it with logging on, then make the map again.');
  const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
  text('mapcount', `${plural(runs, 'run')} \u00b7 ${plural(shownChests.length, 'chest')} \u00b7 ${plural(totalItems, 'drop')}${modeWord[mode]}`);
  text('spotcount', `(${spots.length})`);
  text('typecount', `(${types.length} types, ${totalItems} items)`);
  text('skincount', `(${skins.length} skins, ${totalItems} items)`);
}
describe('all');
text('footer', `Tongtong’s legacy · made ${D.generated}`);

)TPL",
R"TPL(function sortableTable(id, rows, cols, start) {
  const table = document.getElementById(id);
  const body = table.tBodies[0];
  let key = start.key, dir = start.dir;
  const render = () => {
    const sorted = rows.slice().sort((a, b) => {
      const va = a[key], vb = b[key];
      const c = typeof va === 'number' ? va - vb : String(va).localeCompare(String(vb));
      return dir === 'asc' ? c : -c;
    });
    body.replaceChildren();
    for (const r of sorted) {
      const tr = body.insertRow();
      for (const c of cols) {
        const td = tr.insertCell();
        td.textContent = String(r[c]);
        if (typeof r[c] !== 'number') td.className = 'text';
        if (c === 'rate' && r.bar) td.style.background = `linear-gradient(to right, color-mix(in srgb, var(--spot) 35%, transparent) ${r.bar}%, transparent 0)`;
      }
    }
    for (const th of table.tHead.rows[0].cells) {
      if ((th.dataset.key === 'spot' ? 'order' : th.dataset.key) === key) th.dataset.dir = dir; else delete th.dataset.dir;
    }
  };
  for (const th of table.tHead.rows[0].cells) {
    th.addEventListener('click', () => {
      const k = th.dataset.key === 'spot' ? 'order' : th.dataset.key;
      if (k === key) dir = dir === 'asc' ? 'desc' : 'asc';
      else { key = k; dir = th.classList.contains('text') && k !== 'order' ? 'asc' : 'desc'; }
      render();
    });
  }
  render();
  return (newRows) => { rows = newRows; render(); };
}
const setSpotRows = sortableTable('spots', spots, ['spot', 'x', 'y', 'runs_with', 'chance', 'items', 'golds'], {key: 'order', dir: 'asc'});
const setTypeRows = sortableTable('types', types, ['type', 'drops', 'rate', 'golds', 'purples', 'goldrate'], {key: 'drops', dir: 'desc'});
const setSkinRows = sortableTable('skins', skins, ['name', 'type', 'drops', 'rate', 'golds', 'purples'], {key: 'drops', dir: 'desc'});

const spotPick = document.getElementById('spotpick');
const dropRows = (s) => s.chests.flatMap((c) => (c[9] || []).map(([name, type, rarity, req, attribute]) => ({
  spot: s.spot, order: s.order, x: c[1], y: c[2], name, type, rarity, req: Number(req) || 0,
  reqtext: Number(req) ? `${req} ${attribute}`.trim() : '', mode: isHard(c) ? 'HM' : 'NM', run: c[0],
})));
const setDropRows = sortableTable('drops', [], ['spot', 'x', 'y', 'name', 'type', 'rarity', 'reqtext', 'mode', 'run'], {key: 'order', dir: 'asc'});
function showDrops(order) {
  const rows = spots.filter((s) => order === '' || s.order === Number(order)).flatMap(dropRows);
  spotPick.value = String(order);
  text('dropcount', `(${order === '' ? '' : spots[order].spot + ', '}${rows.length} item${rows.length === 1 ? '' : 's'})`);
  setDropRows(rows);
}
function fillSpotPick() {
  spotPick.replaceChildren(new Option('All spots', ''));
  for (const s of spots) spotPick.add(new Option(`${s.spot} (X ${s.x}, Y ${s.y}): ${s.items} items, ${s.golds} gold`, String(s.order)));
  showDrops('');
}
spotPick.addEventListener('change', () => showDrops(spotPick.value));
fillSpotPick();

const modeStats = (hm) => {
  const cs = D.chests.filter((c) => isHard(c) === hm);
  const sum = (i) => cs.reduce((a, c) => a + (c[i] || 0), 0);
  return {runs: new Set(cs.map((c) => c[0])).size, chests: cs.length, items: sum(3), golds: sum(4), purples: sum(6), opens: sum(7), breaks: sum(8)};
};
const NM = modeStats(false), HM = modeStats(true);
const per = (a, b, digits) => b ? (a / b).toFixed(digits) : '\u2014';
const pct = (a, b) => b ? (100 * a / b).toFixed(1) + '%' : '\u2014';
const measures = [
  ['Runs logged', (m) => String(m.runs), null],
  ['Chests opened', (m) => String(m.chests), null],
  ['Chests per run', (m) => per(m.chests, m.runs, 2), (m) => m.runs && m.chests / m.runs],
  ['Golds per run', (m) => per(m.golds, m.runs, 2), (m) => m.runs && m.golds / m.runs],
  ['Purples per run', (m) => per(m.purples, m.runs, 2), (m) => m.runs && m.purples / m.runs],
  ['Gold rate (% of items)', (m) => pct(m.golds, m.items), (m) => m.items && m.golds / m.items],
  ['Purple rate (% of items)', (m) => pct(m.purples, m.items), (m) => m.items && m.purples / m.items],
  ['Lockpicks broken', (m) => String(m.breaks), null],
  ['Lockpick break rate (% of chest opens)', (m) => pct(m.breaks, m.opens), (m) => m.opens && m.breaks / m.opens],
];
const modeBody = document.getElementById('modes').tBodies[0];
for (const [label, show, value] of measures) {
  const tr = modeBody.insertRow();
  tr.insertCell().textContent = label;
  tr.cells[0].className = 'text';
  tr.insertCell().textContent = show(NM);
  tr.insertCell().textContent = show(HM);
  const a = value && value(NM), b = value && value(HM);
  tr.insertCell().textContent = value && NM.runs && HM.runs && a ? `${b >= a ? '+' : ''}${Math.round(100 * (b - a) / a)}%` : '\u2014';
}
if (!NM.runs || !HM.runs) {
  text('modenote', `No ${NM.runs ? 'hard' : 'normal'} mode runs logged on this map yet: the comparison fills in once you have runs in both modes.`);
}
const modePick = document.getElementById('modepick');
if (!NM.runs || !HM.runs) document.getElementById('modewrap').hidden = true;
modePick.addEventListener('change', () => {
  build(modePick.value);
  describe(modePick.value);
  setSpotRows(spots);
  setTypeRows(types);
  setSkinRows(skins);
  fillSpotPick();
  draw();
});

const STORE = 'chest-run-logger-' + (D.map.map_id || D.name) + '-' + (SHARED ? 'copy-' + SHARED.id + '-' : '');
const load = (k, fallback) => { try { return JSON.parse(localStorage.getItem(STORE + k)) ?? fallback; } catch (e) { return fallback; } };
const save = (k, v) => { try { localStorage.setItem(STORE + k, JSON.stringify(v)); } catch (e) { } };
let strokes = load('route', SHARED && SHARED.route);
if (!strokes) {
  try { strokes = JSON.parse(localStorage.getItem('chest-run-logger-route-' + (D.map.map_id || D.name))) || []; } catch (e) { strokes = []; }
}
let pins = load('pins', SHARED ? SHARED.pins : []);
const freeNotes = document.getElementById('freenotes');
freeNotes.value = load('notes', SHARED ? SHARED.notes : '');
freeNotes.addEventListener('input', () => save('notes', freeNotes.value));
if (SHARED) text('notesnote', `This is a saved copy from ${SHARED.saved}, with its route, map notes and text inside the file. Changes you make here stay in this browser until you save a new copy.`);
document.getElementById('sharebtn').addEventListener('click', () => {
  const now = new Date();
  const mine = {id: now.getTime(), saved: now.toLocaleString(), route: strokes, pins, notes: freeNotes.value};
  const json = JSON.stringify(mine).replace(/</g, '\\u003c');
  const html = SOURCE.replace(/const SHARED = .*;/, () => `const SHARED = ${json};`);
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([html], {type: 'text/html'}));
  link.download = D.name.replace(/[<>:"\/\\|?*]/g, '_') + ' (with my notes).html';
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
  text('sharehint', `Saved as "${link.download}" where your browser puts downloads.`);
});

let mode = '';
const drawBtn = document.getElementById('drawbtn'), undoBtn = document.getElementById('undobtn');
const clearBtn = document.getElementById('clearbtn'), pinBtn = document.getElementById('pinbtn');
const syncButtons = () => {
  drawBtn.textContent = mode === 'draw' ? 'Done drawing' : 'Draw my route';
  drawBtn.classList.toggle('on', mode === 'draw');
  pinBtn.textContent = mode === 'pin' ? 'Done with notes' : 'Add notes on the map';
  pinBtn.classList.toggle('on', mode === 'pin');
  pinBtn.classList.toggle('pinmode', mode === 'pin');
  undoBtn.disabled = clearBtn.disabled = !strokes.length;
  text('hint', mode === 'draw' ? 'Hold the mouse button and drag on the map. Each drag is one stroke.'
    : mode === 'pin' ? 'Click the map to add a note. Click a note to change it, or empty its text to remove it.' : '');
  document.getElementById('map').classList.toggle('editing', !!mode);
};
drawBtn.addEventListener('click', () => { mode = mode === 'draw' ? '' : 'draw'; syncButtons(); draw(); });
pinBtn.addEventListener('click', () => { mode = mode === 'pin' ? '' : 'pin'; syncButtons(); draw(); });
undoBtn.addEventListener('click', () => { strokes.pop(); save('route', strokes); syncButtons(); draw(); });
clearBtn.addEventListener('click', () => { if (confirm('Erase the route you drew on this map?')) { strokes = []; save('route', strokes); syncButtons(); draw(); } });
syncButtons();

const el = (name, attrs, parent) => {
  const n = document.createElementNS(SVGNS, name);
  for (const k in attrs) n.setAttribute(k, attrs[k]);
  if (parent) parent.appendChild(n);
  return n;
};

const traps = (D.map.planes || []).flat();
const xs = D.chests.map((c) => c[1]).concat(traps.flatMap((t) => [t[0], t[1], t[3], t[4]]), PORTALS.map((p) => p[0]));
const ys = D.chests.map((c) => c[2]).concat(traps.flatMap((t) => [t[2], t[5]]), PORTALS.map((p) => p[1]));
const PAD = 600;
const x0 = Math.min(...xs) - PAD, x1 = Math.max(...xs) + PAD, y0 = Math.min(...ys) - PAD, y1 = Math.max(...ys) + PAD;

function niceStep(span, count) {
  const raw = span / count, mag = Math.pow(10, Math.floor(Math.log10(raw)));
  for (const m of [1, 2, 2.5, 5, 10]) if (m * mag >= raw) return m * mag;
  return 10 * mag;
}
const fmtK = (v) => (Math.abs(v) >= 1000 ? (v / 1000) + 'k' : String(v));

function draw() {
  const box = document.getElementById('map');
  box.replaceChildren();
  const m = {top: 12, right: 12, bottom: 28, left: 46};
  const W = Math.max(280, box.clientWidth || 600);
  const iw = Math.min(W - m.left - m.right, 860 * (x1 - x0) / (y1 - y0));
  const ih = iw * (y1 - y0) / (x1 - x0);
  const VW = iw + m.left + m.right, H = ih + m.top + m.bottom;
  const X = (v) => (v - x0) / (x1 - x0) * iw;
  const Y = (v) => ih - (v - y0) / (y1 - y0) * ih;
  const maxRuns = Math.max(1, ...spots.map((s) => s.runs_with));
  const rMax = Math.max(14, Math.min(28, iw / 22));
  const R = (n) => maxRuns === 1 ? 6 : 6 + (rMax - 6) * (Math.sqrt(n) - 1) / (Math.sqrt(maxRuns) - 1);
  const OP = (n) => maxRuns === 1 ? 0.6 : 0.3 + 0.65 * (n - 1) / (maxRuns - 1);

  const svg = el('svg', {viewBox: `0 0 ${VW} ${H}`, role: 'img', 'aria-label': `Map of ${D.name} with ${spots.length} chest spots and its exits`}, box);
  svg.style.maxWidth = VW + 'px';
  const g = el('g', {transform: `translate(${m.left},${m.top})`}, svg);
  const f = (v) => v.toFixed(1);
  let d = '';
  for (const t of traps) d += `M${f(X(t[0]))},${f(Y(t[2]))}L${f(X(t[1]))},${f(Y(t[2]))}L${f(X(t[4]))},${f(Y(t[5]))}L${f(X(t[3]))},${f(Y(t[5]))}Z`;
  el('path', {d, style: 'fill: var(--ground); stroke: var(--ground); stroke-width: .8px; stroke-linejoin: round'}, el('g', {opacity: .45}, g));

  const nt = Math.max(3, Math.floor(iw / 90));
  const sx = niceStep(x1 - x0, nt), sy = niceStep(y1 - y0, nt);
  el('line', {x1: 0, x2: iw, y1: ih, y2: ih, class: 'axisline'}, g);
  el('line', {x1: 0, x2: 0, y1: 0, y2: ih, class: 'axisline'}, g);
  for (let v = Math.ceil(x0 / sx) * sx; v <= x1; v += sx) {
    el('line', {x1: X(v), x2: X(v), y1: ih, y2: ih + 5, class: 'axisline'}, g);
    el('text', {x: X(v), y: ih + 18, 'text-anchor': 'middle', class: 'axis'}, g).textContent = fmtK(v);
  }
  for (let v = Math.ceil(y0 / sy) * sy; v <= y1; v += sy) {
    el('line', {x1: -5, x2: 0, y1: Y(v), y2: Y(v), class: 'axisline'}, g);
    el('text', {x: -8, y: Y(v) + 4, 'text-anchor': 'end', class: 'axis'}, g).textContent = fmtK(v);
  }

  for (const c of shownChests) el('circle', {cx: X(c[1]), cy: Y(c[2]), r: 2.5, style: 'fill: var(--fg); fill-opacity: .55'}, g);

  const tip = document.createElement('div');
  tip.className = 'tip';
  tip.hidden = true;
  box.appendChild(tip);
  const showTip = (ev, title, lines) => {
    tip.replaceChildren();
    const b = document.createElement('b');
    b.textContent = title;
    tip.appendChild(b);
    for (const t of lines) { const div = document.createElement('div'); div.textContent = t; tip.appendChild(div); }
    tip.hidden = false;
    const r = box.getBoundingClientRect();
    const px = ev.clientX - r.left, py = ev.clientY - r.top;
    tip.style.left = Math.min(Math.max(0, px + 12), box.clientWidth - tip.offsetWidth) + 'px';
    tip.style.top = (py - tip.offsetHeight - 10 < 0 ? py + 14 : py - tip.offsetHeight - 10) + 'px';
  };
  const hideTip = () => { tip.hidden = true; };
  const hover = (node, title, lines) => {
    node.addEventListener('pointerenter', (ev) => showTip(ev, title, lines));
    node.addEventListener('pointermove', (ev) => showTip(ev, title, lines));
    node.addEventListener('pointerleave', hideTip);
  };

  for (const s of spots.slice().sort((a, b) => a.runs_with - b.runs_with)) {
    const c = el('circle', {class: 'spot', cx: X(s.x), cy: Y(s.y), r: R(s.runs_with), style: `fill: var(--spot); fill-opacity: ${OP(s.runs_with)}; stroke: var(--panel); stroke-width: 2px`}, g);
    hover(c, `${s.spot} \u00b7 ${s.chance}% of runs`, [`X ${s.x}, Y ${s.y}`, `Chest in ${s.runs_with} run${s.runs_with > 1 ? 's' : ''}`, `${s.items} items, ${s.golds} gold`, 'Click to list the drops']);
    c.addEventListener('click', () => {
      showDrops(s.order);
      const card = document.getElementById('dropcard');
      card.open = true;
      card.scrollIntoView({behavior: 'smooth', block: 'start'});
    });
  }
  for (const s of spots) {
    if (s.runs_with < 2) continue;
    el('text', {x: X(s.x), y: Y(s.y) - R(s.runs_with) - 4, 'text-anchor': 'middle', class: 'pct'}, g).textContent = s.chance + '%';
  }

  const line = (pts) => pts.map((p, i) => `${i ? 'L' : 'M'}${f(X(p[0]))},${f(Y(p[1]))}`).join('');
  const mineLayer = el('g', {style: 'pointer-events: none'}, g);
  const mineStyle = 'fill: none; stroke: var(--mine); stroke-width: 5px; stroke-opacity: .8; stroke-linejoin: round; stroke-linecap: round';
  for (const s of strokes) el('path', {d: line(s), style: mineStyle}, mineLayer);

  for (const [px, py, exit, guessed, spawn] of PORTALS) {
    const p = el('path', {d: 'M0,-8L8,0L0,8L-8,0Z', transform: `translate(${X(px)},${Y(py)})`, style: 'fill: var(--portal); stroke: var(--panel); stroke-width: 2px'}, g);
    hover(p, exit ? (guessed ? `Probably leads to ${exit}` : `Exit to ${exit}`) : 'Portal (destination unknown yet)',
      guessed ? [`X ${px}, Y ${py}`, 'Guessed from the world map; walk through it once to confirm.']
        : spawn ? [`X ${px}, Y ${py}`, `Where you arrive from ${exit}; its portal is close by.`] : [`X ${px}, Y ${py}`]);
  }
  const groups = new Map();
  for (const [px, py, exit] of PORTALS) {
    if (!exit) continue;
    if (!groups.has(exit)) groups.set(exit, []);
    groups.get(exit).push([X(px), Y(py)]);
  }
  for (const [exit, pts] of groups) {
    const ex = pts.reduce((a, p) => a + p[0], 0) / pts.length, ey = pts.reduce((a, p) => a + p[1], 0) / pts.length;
)TPL",
R"TPL(    el('text', {x: Math.min(Math.max(ex, 55), iw - 55), y: ey < 24 ? ey + 24 : ey - 12, 'text-anchor': 'middle', class: 'exit'}, g).textContent = exit;
  }

  const pinLayer = el('g', {}, g);
  for (const pin of pins) {
    const px = X(pin[0]), py = Y(pin[1]);
    el('circle', {cx: px, cy: py, r: 6, style: 'fill: var(--pin); stroke: var(--panel); stroke-width: 2px'}, pinLayer);
    const right = px < iw - 140;
    el('text', {x: right ? px + 10 : px - 10, y: py + 4, 'text-anchor': right ? 'start' : 'end', class: 'pinlabel'}, pinLayer).textContent = pin[2];
  }

  if (!mode) return;
  const pad = el('rect', {x: 0, y: 0, width: iw, height: ih, style: 'fill: transparent'}, g);
  const toGame = (ev) => {
    const pt = svg.createSVGPoint();
    pt.x = ev.clientX; pt.y = ev.clientY;
    const p = pt.matrixTransform(svg.getScreenCTM().inverse());
    const gx = (p.x - m.left) / iw * (x1 - x0) + x0, gy = (1 - (p.y - m.top) / ih) * (y1 - y0) + y0;
    return [[Math.round(gx), Math.round(gy)], [p.x - m.left, p.y - m.top]];
  };
  if (mode === 'pin') {
    pad.addEventListener('click', (ev) => {
      const [gp, sp] = toGame(ev);
      const near = pins.findIndex((pin) => Math.hypot(X(pin[0]) - sp[0], Y(pin[1]) - sp[1]) < 12);
      const old = near >= 0 ? pins[near][2] : '';
      const value = prompt(near >= 0 ? 'Change this note (leave empty to remove it):' : 'Note for this place:', old);
      if (value === null) return;
      const clean = value.trim();
      if (near >= 0) {
        if (clean) pins[near][2] = clean; else pins.splice(near, 1);
      } else if (clean) {
        pins.push([gp[0], gp[1], clean]);
      }
      save('pins', pins);
      draw();
    });
    return;
  }
  let live = null, current = null, lastPx = null;
  pad.addEventListener('pointerdown', (ev) => {
    ev.preventDefault();
    pad.setPointerCapture(ev.pointerId);
    const [gp, sp] = toGame(ev);
    current = [gp];
    lastPx = sp;
    live = el('path', {d: line(current), style: mineStyle}, mineLayer);
  });
  pad.addEventListener('pointermove', (ev) => {
    if (!current) return;
    const [gp, sp] = toGame(ev);
    if (Math.hypot(sp[0] - lastPx[0], sp[1] - lastPx[1]) < 3) return;
    current.push(gp);
    lastPx = sp;
    live.setAttribute('d', line(current));
  });
  const finish = () => {
    if (!current) return;
    if (current.length > 1) { strokes.push(current); save('route', strokes); }
    current = null;
    syncButtons();
    draw();
  };
  pad.addEventListener('pointerup', finish);
  pad.addEventListener('pointercancel', finish);
}
draw();
let resizeTimer = 0;
window.addEventListener('resize', () => { clearTimeout(resizeTimer); resizeTimer = setTimeout(draw, 100); });
)TPL",
R"TPL(const WEAPON_MODS = D.mods || [];
const modStyle = document.createElement('style');
modStyle.textContent = `
details.modtype { border-top: 1px solid var(--line); padding: 10px 0 2px; }
details.modtype > summary { cursor: pointer; font-weight: 600; font-size: 15px; }
.modtype h3 { font-size: 12px; color: var(--muted); font-weight: 600; margin: 12px 0 2px; text-transform: uppercase; letter-spacing: .04em; }
.modtype table th { cursor: default; }
.modtype th:first-child { width: 60%; }
tr.modrow { cursor: pointer; }
.modtype > .tablewrap > table > tbody > tr:not(.modrow):not(.modmore) > td:first-child { padding-left: 24px; }
tr.modrow:hover td { background-color: color-mix(in srgb, var(--spot) 8%, transparent); }
tr.modrow td:first-child::before { content: "\\25B8"; color: var(--muted); display: inline-block; width: 16px; }
tr.modrow.open td:first-child::before { content: "\\25BE"; }
tr.modmore > td { background: var(--bg); padding: 8px 8px 10px 24px; }
.breakdown { display: flex; flex-wrap: wrap; align-items: flex-start; gap: 10px 40px; }
.breakdown table { width: auto; min-width: 230px; }
.breakdown th, .breakdown td { border: 0; padding: 2px 10px 2px 0; }
.breakdown th:first-child { width: auto; }
.vbar { display: inline-block; height: 9px; background: color-mix(in srgb, var(--spot) 65%, transparent); border-radius: 2px; vertical-align: middle; }
`;
document.head.append(modStyle);

const modCard = document.createElement('details');
modCard.className = 'card';
modCard.open = true;
modCard.innerHTML = `<summary>Mods on identified weapons <span class="count" id="modcount"></span></summary>
<p class="note" id="modnote"></p>
<div id="modtypes"></div>`;
document.getElementById('types').closest('details').after(modCard);

const isBaseStat = (l) => /\(Requires \d+ [^)]*\)/.test(l) || /Dmg: \d/.test(l) || /^Armor: \d/.test(l);
const parseMods = (description) => {
  const lines = description.split(' | ').map((l) => l.trim());
  const lastBase = lines.reduce((at, l, i) => (isBaseStat(l) ? i : at), -1);
  return lines.map((l, i) => ({l, base: i <= lastBase}))
    .filter(({l}) => /\d/.test(l) && !/^Value: /.test(l) && !/^Requires \d/.test(l))
    .map(({l, base}) => {
      const line = l.replace(/\s*\(Requires \d+ [^)]*\)/, '').trim();
      return {base, family: line.replace(/\d+(-\d+)?/g, (m) => (m.includes('-') ? '#-#' : '#')), value: (line.match(/\d+(-\d+)?%?/g) || []).join(' ')};
    });
};
const familyOf = (line) => line.replace(/\d+(-\d+)?/g, (m) => (m.includes('-') ? '#-#' : '#'));
const isDrawback = (l) => /^(Armor|Energy|Energy regeneration|Health|Health regeneration) -\d/.test(l);
// Upgrades show as a 0x2408 block followed by their effects; whatever is neither that nor already there before identifying is inherent.
function inherentMods(description, identifiedRaw, dropRaw) {
  if (!identifiedRaw) return null;
  const lines = description.split(' | ').map((l) => l.trim());
  const lastBase = lines.reduce((at, l, i) => (isBaseStat(l) ? i : at), -1);
  const extra = lines.filter((l, i) => i > lastBase && /\d/.test(l) && !/^Value: /.test(l) && !/^Requires \d/.test(l));
  const before = new Set(dropRaw.split('; ').filter(Boolean));
  let inUpgrade = false, upgradeEffects = 0;
  for (const m of identifiedRaw.split('; ').filter(Boolean)) {
    const id = m.split(':')[0];
    if (id === '0x2408') { inUpgrade = true; continue; }
    if (before.has(m)) { inUpgrade = false; continue; }
    if (inUpgrade && id !== '0x2530' && id !== '0x24b8') upgradeEffects += 1;
  }
  const own = [];
  for (const l of extra.slice(0, Math.max(0, extra.length - upgradeEffects))) {
    if (isDrawback(l) && own.length) own[own.length - 1] += ' / ' + familyOf(l);
    else own.push(familyOf(l));
  }
  return own;
}
const PARSED = WEAPON_MODS.map(([name, type, rarity, hm, description, identifiedRaw, dropRaw]) =>
  ({name, type, rarity, hm, mods: parseMods(description), inherent: inherentMods(description, identifiedRaw || '', dropRaw || '')}));
const DUAL_MOD_TYPES = new Set(['Wand', 'Offhand', 'Shield']);
function inherentRows(type, items) {
  const known = items.filter((p) => p.inherent);
  const dual = DUAL_MOD_TYPES.has(type);
  const groups = dual
    ? [['No inherent mod', (n) => n === 0], ['Single mod', (n) => n === 1], ['Dual mod', (n) => n >= 2]]
    : [['No inherent mod', (n) => n === 0], ['Inherent mod', (n) => n >= 1]];
  return groups.map(([label, test]) => {
    const row = {mod: label, items: 0, values: new Map(), skins: new Map()};
    for (const p of known.filter((p) => test(p.inherent.length))) {
      row.items += 1;
      row.skins.set(p.name, (row.skins.get(p.name) || 0) + 1);
      if (p.inherent.length) {
        const combo = p.inherent.join(' + ');
        row.values.set(combo, (row.values.get(combo) || 0) + 1);
      }
    }
    return row;
  });
}

function tallyMods(items, base) {
  const byFamily = new Map();
  for (const item of items) {
    const counted = new Set();
    for (const m of item.mods) {
      if (m.base !== base) continue;
      const f = byFamily.get(m.family) || {mod: m.family, items: 0, values: new Map(), skins: new Map()};
      if (!counted.has(m.family)) {
        f.items += 1;
        f.skins.set(item.name, (f.skins.get(item.name) || 0) + 1);
        counted.add(m.family);
      }
      if (m.value) f.values.set(m.value, (f.values.get(m.value) || 0) + 1);
      byFamily.set(m.family, f);
    }
  }
  return [...byFamily.values()].sort((a, b) => b.items - a.items || a.mod.localeCompare(b.mod));
}

const firstNumber = (v) => parseFloat(v) || 0;
function breakdownTable(title, entries, total) {
  const table = document.createElement('table');
  table.innerHTML = `<thead><tr><th class="text">${title}</th><th>Items</th><th>%</th><th></th></tr></thead><tbody></tbody>`;
  const top = Math.max(1, ...entries.map(([, n]) => n));
  for (const [label, n] of entries) {
    const tr = table.tBodies[0].insertRow();
    tr.insertCell().textContent = label;
    tr.cells[0].className = 'text';
    tr.insertCell().textContent = n;
    tr.insertCell().textContent = Math.round(100 * n / total);
    const bar = document.createElement('span');
    bar.className = 'vbar';
    bar.style.width = `${Math.round(90 * n / top)}px`;
    tr.insertCell().append(bar);
  }
  return table;
}

const openTypes = new Set(), openRows = new Set();
function modTable(type, title, rows, itemCount, detail = 'Value') {
  const wrap = document.createElement('div');
  wrap.className = 'tablewrap';
  const table = document.createElement('table');
  table.innerHTML = `<thead><tr><th class="text">${title}</th><th>Items</th><th>% of items</th></tr></thead><tbody></tbody>`;
  const body = table.tBodies[0];
  const top = Math.max(1, ...rows.map((r) => r.items));
  for (const r of rows) {
    const key = `${type}|${title}|${r.mod}`;
    const tr = body.insertRow();
    tr.className = r.items ? 'modrow' : '';
    tr.insertCell().textContent = r.mod;
    tr.cells[0].className = 'text';
    tr.insertCell().textContent = r.items;
    const rate = tr.insertCell();
    rate.textContent = Math.round(1000 * r.items / itemCount) / 10;
    rate.style.background = `linear-gradient(to right, color-mix(in srgb, var(--spot) 35%, transparent) ${85 * r.items / top}%, transparent 0)`;
    if (!r.items) continue;
    const more = body.insertRow();
    more.className = 'modmore';
    const cell = more.insertCell();
    cell.colSpan = 3;
    const box = document.createElement('div');
    box.className = 'breakdown';
    const values = [...r.values].sort(detail === 'Value'
      ? (a, b) => firstNumber(b[0]) - firstNumber(a[0]) || b[0].localeCompare(a[0])
      : (a, b) => b[1] - a[1] || a[0].localeCompare(b[0]));
    if (values.length) box.append(breakdownTable(detail, values, r.items));
    box.append(breakdownTable('Skin', [...r.skins].sort((a, b) => b[1] - a[1]), r.items));
    cell.append(box);
    const show = (open) => { more.hidden = !open; tr.classList.toggle('open', open); };
    show(openRows.has(key));
    tr.addEventListener('click', () => {
      const open = !openRows.has(key);
      if (open) openRows.add(key); else openRows.delete(key);
      show(open);
    });
  }
  wrap.append(table);
  return wrap;
}

let modMode = 'all';
function showMods() {
  const items = PARSED.filter((p) => modMode === 'all' || (modMode === 'hm') === !!p.hm);
  const byType = new Map();
  for (const p of items) byType.set(p.type, [...(byType.get(p.type) || []), p]);
  const groups = [...byType].sort((a, b) => b[1].length - a[1].length || a[0].localeCompare(b[0]));
  if (!openTypes.size && groups.length) openTypes.add(groups[0][0]);
  const holder = document.getElementById('modtypes');
  holder.replaceChildren();
  for (const [type, ofType] of groups) {
    const block = document.createElement('details');
    block.className = 'modtype';
    block.open = openTypes.has(type);
    block.innerHTML = `<summary>${type} <span class="count">(${ofType.length} identified)</span></summary>`;
    block.addEventListener('toggle', () => { if (block.open) openTypes.add(type); else openTypes.delete(type); });
    const mods = tallyMods(ofType, false), base = tallyMods(ofType, true);
    const withInherent = ofType.filter((p) => p.inherent).length;
    if (withInherent) {
      block.insertAdjacentHTML('beforeend', '<h3>Inherent mods</h3>');
      block.append(modTable(type, 'Inherent', inherentRows(type, ofType), withInherent, 'Mod'));
    }
    if (mods.length) {
      block.insertAdjacentHTML('beforeend', '<h3>All mods, inherent and upgrades</h3>');
      block.append(modTable(type, 'Mod', mods, ofType.length));
    }
    if (base.length) {
      block.insertAdjacentHTML('beforeend', '<h3>Base stats</h3>');
      block.append(modTable(type, 'Stat', base, ofType.length));
    }
    holder.append(block);
  }
  text('modcount', `(${items.length} item${items.length === 1 ? '' : 's'}${modeWord[modMode]})`);
  text('modnote', PARSED.length
    ? 'Every weapon, offhand and shield from a chest here that was identified with the logger loaded, by type. % of items = items of that type with the mod. Click a row to see the values (highest first) and the skins it came on. Inherent mods = the item’s own mods, without the prefix and suffix upgrades (an upgrade like Hale or of Enchanting is not counted); click a row to see which mods. Base stats = what the item showed before it was identified: damage, energy or armor, and the built-in energy and skill recharge of staves.'
    : 'No identified weapons on this map yet. Identify your chest drops with "Identify & log" in the plugin, then make the map again.');
}
modePick.addEventListener('change', () => { modMode = modePick.value; showMods(); });
showMods();
)TPL",
R"TPL(modStyle.textContent += '.modtype .reqtable th:first-child { width: 20%; } .breakdown td.text { white-space: nowrap; }';
const MAX_STAT = {Axe: '6-28', Bow: '15-28', Daggers: '7-17', Hammer: '19-35', Scythe: '9-41', Spear: '14-27', Staff: '11-22', Sword: '15-22', Wand: '11-22', Offhand: 'Energy +12', Shield: 'Armor 16'};
const FIRST_TYPES = ['Sword', 'Offhand', 'Shield'];
const reqCard = document.createElement('details');
reqCard.className = 'card';
reqCard.open = true;
reqCard.innerHTML = `<summary>Requirements <span class="count" id="reqcount"></span></summary>
<p class="note">Every weapon, offhand and shield from a chest here, identified or not, by type. For each requirement: all items, then golds and purples (% of the golds, % of the purples of that type). At max = items with the best damage of that type (energy for offhands, armor for shields). Click a row to see the damage, energy or armor values, the attributes and the skins.</p>
<div class="controls"><label>Attribute <select id="reqattr"></select></label></div>
<div id="reqtypes"></div>`;
modCard.after(reqCard);

const statKey = (v) => (v.match(/\d+/g) || []).map(Number).reduce((a, b) => a + b, 0);
const reqAttr = document.getElementById('reqattr');
const openReqTypes = new Set(FIRST_TYPES), openReqRows = new Set();
const pctOf = (n, total) => (total ? Math.round(1000 * n / total) / 10 : 0);

function reqTable(type, drops) {
  const golds = drops.filter((d) => d.rarity === 'Gold').length, purples = drops.filter((d) => d.rarity === 'Purple').length;
  const byReq = new Map();
  for (const d of drops) byReq.set(d.req, [...(byReq.get(d.req) || []), d]);
  const wrap = document.createElement('div');
  wrap.className = 'tablewrap';
  const table = document.createElement('table');
  table.className = 'reqtable';
  table.innerHTML = '<thead><tr><th class="text">Requirement</th><th>Items</th><th>%</th><th>Golds</th><th>% of golds</th><th>Purples</th><th>% of purples</th><th>At max %</th></tr></thead><tbody></tbody>';
  const body = table.tBodies[0];
  const top = Math.max(1, ...[...byReq.values()].map((ds) => ds.length));
  for (const [req, ds] of [...byReq].sort((a, b) => a[0] - b[0])) {
    const key = `${type}|${req}`;
    const g = ds.filter((d) => d.rarity === 'Gold').length, p = ds.filter((d) => d.rarity === 'Purple').length;
    const withStat = ds.filter((d) => d.stat);
    const atMax = withStat.filter((d) => d.stat === MAX_STAT[type]).length;
    const tr = body.insertRow();
    tr.className = 'modrow';
    const cells = [req ? `Req ${req}` : 'No requirement', ds.length, pctOf(ds.length, drops.length), g, pctOf(g, golds), p, pctOf(p, purples),
      MAX_STAT[type] && withStat.length ? pctOf(atMax, withStat.length) : '—'];
    for (const c of cells) tr.insertCell().textContent = c;
    tr.cells[0].className = 'text';
    tr.cells[2].style.background = `linear-gradient(to right, color-mix(in srgb, var(--spot) 35%, transparent) ${85 * ds.length / top}%, transparent 0)`;
    const more = body.insertRow();
    more.className = 'modmore';
    const cell = more.insertCell();
    cell.colSpan = cells.length;
    const box = document.createElement('div');
    box.className = 'breakdown';
    const count = (pick) => {
      const m = new Map();
      for (const d of ds) if (pick(d)) m.set(pick(d), (m.get(pick(d)) || 0) + 1);
      return m;
    };
    const stats = [...count((d) => d.stat)].sort((a, b) => statKey(b[0]) - statKey(a[0]) || b[0].localeCompare(a[0]))
      .map(([v, n]) => [v === MAX_STAT[type] ? `${v} (max)` : v, n]);
    if (stats.length) box.append(breakdownTable(type === 'Offhand' ? 'Energy' : type === 'Shield' ? 'Armor' : 'Damage', stats, withStat.length));
    if (!reqAttr.value) box.append(breakdownTable('Attribute', [...count((d) => d.attribute)].sort((a, b) => b[1] - a[1]), ds.length));
    box.append(breakdownTable('Skin', [...count((d) => d.name)].sort((a, b) => b[1] - a[1]), ds.length));
    cell.append(box);
    const show = (open) => { more.hidden = !open; tr.classList.toggle('open', open); };
    show(openReqRows.has(key));
    tr.addEventListener('click', () => {
      const open = !openReqRows.has(key);
      if (open) openReqRows.add(key); else openReqRows.delete(key);
      show(open);
    });
  }
  wrap.append(table);
  return wrap;
}

function showReqs(refill) {
  const all = shownChests.flatMap((c) => (c[9] || []).map(([name, type, rarity, req, attribute, stat]) => ({name, type, rarity, req: Number(req) || 0, attribute: attribute || '', stat: stat || ''})))
    .filter((d) => MAX_STAT[d.type]);
  if (refill) {
    const keep = reqAttr.value;
    const attrs = [...new Set(all.map((d) => d.attribute).filter((a) => a && a !== 'None'))].sort();
    reqAttr.replaceChildren(new Option('All attributes', ''));
    for (const a of attrs) reqAttr.add(new Option(a, a));
    reqAttr.value = attrs.includes(keep) ? keep : '';
  }
  const drops = all.filter((d) => !reqAttr.value || d.attribute === reqAttr.value);
  const byType = new Map();
  for (const d of drops) byType.set(d.type, [...(byType.get(d.type) || []), d]);
  const rank = (t) => (FIRST_TYPES.includes(t) ? FIRST_TYPES.indexOf(t) : FIRST_TYPES.length);
  const groups = [...byType].sort((a, b) => rank(a[0]) - rank(b[0]) || b[1].length - a[1].length || a[0].localeCompare(b[0]));
  const holder = document.getElementById('reqtypes');
  holder.replaceChildren();
  for (const [type, ds] of groups) {
    const block = document.createElement('details');
    block.className = 'modtype';
    block.open = openReqTypes.has(type);
    const golds = ds.filter((d) => d.rarity === 'Gold').length, purples = ds.filter((d) => d.rarity === 'Purple').length;
    block.innerHTML = `<summary>${type} <span class="count">(${ds.length} items: ${golds} gold, ${purples} purple)</span></summary>`;
    block.addEventListener('toggle', () => { if (block.open) openReqTypes.add(type); else openReqTypes.delete(type); });
    block.append(reqTable(type, ds));
    holder.append(block);
  }
  text('reqcount', `(${drops.length} item${drops.length === 1 ? '' : 's'}${reqAttr.value ? ', ' + reqAttr.value : ''}${modeWord[modePick.value]})`);
}
reqAttr.addEventListener('change', () => showReqs(false));
modePick.addEventListener('change', () => showReqs(true));
showReqs(true);
</script>
</body>
</html>
)TPL",
};
