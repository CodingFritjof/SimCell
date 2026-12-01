import { validateRun, summarizeFrame, playbackIndex } from './run-data.mjs';

const $ = id => document.getElementById(id);
const palette = ['#6ce3bd', '#f6bf6b', '#bdadff', '#7dc8ed', '#eaa4b3', '#bfdc78'];
const plotPalette = ['#3aa588', '#d59a40', '#9c86d2', '#579ac0', '#ce8291', '#91ae55'];
const speciesColor = (species, i, colors = palette) => colors[({ signal:0, protein:1, inhibitor:2 })[species] ?? i % colors.length];
const translate = word => ({ open:'offen', closed:'gehemmt', resting:'inaktiv', active:'aktiv', signal:'Signal', protein:'Protein', inhibitor:'Inhibitor' })[word] ?? word;
const format = number => number.toLocaleString('de-DE', { maximumFractionDigits:2, minimumFractionDigits:2 });
let run, frameIndex = 0, playing = false, playhead = 0, lastTime = 0, series = [], world;
let rows = [], canvasWidth = 0, canvasHeight = 0;
const scene = $('scene'), history = $('history');
const reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}
function error(message) { $('error').textContent = message; $('error').hidden = !message; }
function pause() {
  playing = false; $('play').setAttribute('aria-pressed', 'false');
  $('play-text').textContent = 'Abspielen'; $('play-icon').textContent = '▶\uFE0E';
  $('record-label').textContent = 'Native Aufzeichnung';
}
function fit(canvas) {
  const rect = canvas.getBoundingClientRect(), scale = Math.min(devicePixelRatio || 1, 2);
  if (canvas.width !== Math.round(rect.width * scale) || canvas.height !== Math.round(rect.height * scale)) {
    canvas.width = Math.round(rect.width * scale); canvas.height = Math.round(rect.height * scale);
  }
  const context = canvas.getContext('2d'); context.setTransform(scale, 0, 0, scale, 0, 0);
  return [context, rect.width, rect.height];
}
function loadRun(document) {
  const candidate = validateRun(document);
  pause(); run = candidate; frameIndex = 0; playhead = run.frames[0].tick;
  $('scene-title').textContent = run.model.compartments.length === 3 ? 'Drei Kompartimente' : `${run.model.compartments.length} Kompartimente`;
  $('timeline').max = String(run.frames.length - 1);
  $('timeline').disabled = false;
  for (const id of ['play', 'restart', 'previous', 'next']) $(id).disabled = false;
  $('end-time').textContent = `${format(run.frames.at(-1).tick * run.manifest.tick_seconds)} s`;
  $('compartments').replaceChildren(); rows = [];
  run.model.compartments.forEach(compartment => {
    const row = element('div', 'compartment-row');
    row.append(element('span', 'compartment-token', compartment.id));
    const text = element('div');
    const description = run.model.places.filter(p => p.compartment === compartment.id).map(p => translate(p.species)).join(', ');
    text.append(element('span', 'compartment-name', `Kompartiment ${compartment.id}`));
    const amount = element('span', 'compartment-amount', description); text.append(amount); row.append(text);
    const status = element('span', 'module-status', '—'); row.append(status); $('compartments').append(row);
    rows.push({ amount, status });
  });
  $('legend').replaceChildren();
  run.model.species.forEach((species, i) => {
    const item = element('span', '', translate(species)), dot = element('i');
    dot.style.setProperty('--color', speciesColor(species, i, plotPalette)); item.prepend(dot); $('legend').append(item);
  });
  const info = run.manifest;
  const metadata = [ ['Modell', run.model.name], ['Modellkennung', info.model_hash], ['Engine', info.engine.version],
    ['Revision', info.engine.revision], ['Ausführungsprofil', info.profile], ['Compiler / System', `${info.engine.compiler} / ${info.engine.platform}`],
    ['Zufallsschlüssel', String(info.seed)], ['Tickdauer', `${info.tick_seconds} s`], ['Zustandsbilder', String(run.frames.length)],
    ['Ergebniskennung', run.metrics?.final_state_hash ?? 'nicht angegeben'] ];
  $('manifest').replaceChildren();
  for (const [label, value] of metadata) $('manifest').append(element('dt', '', label), element('dd', '', String(value ?? 'nicht angegeben')));
  series = run.frames.map(frame => summarizeFrame(run, frame));
  const positions = run.model.compartments.map(c => c.position);
  // Fixed projection for the entire recording. Position data are supplied by the native core.
  world = { minX:Infinity, maxX:-Infinity, minY:Infinity, maxY:-Infinity };
  const include = p => { world.minX = Math.min(world.minX, p[0]); world.maxX = Math.max(world.maxX, p[0]); world.minY = Math.min(world.minY, p[1]); world.maxY = Math.max(world.maxY, p[1]); };
  positions.forEach(include);
  run.frames.forEach(frame => frame.particles.slice(0, 2000).forEach(p => include(p.position)));
  error(''); render();
}
function select(index) {
  frameIndex = Math.max(0, Math.min(run.frames.length - 1, index));
  playhead = run.frames[frameIndex].tick; render();
}
function render() {
  if (!run) return;
  const frame = run.frames[frameIndex], summary = series[frameIndex], time = frame.tick * run.manifest.tick_seconds;
  $('sim-time').textContent = format(time); $('tick-label').textContent = `Tick ${frame.tick} von ${run.frames.at(-1).tick}`;
  $('current-time').textContent = `${format(time)} s`; $('transit-count').textContent = summary.transit.toLocaleString('de-DE');
  $('timeline').value = String(frameIndex); $('timeline').setAttribute('aria-valuetext', `Tick ${frame.tick}, ${format(time)} Sekunden`);
  $('balance-status').textContent = summary.balanced ? 'Ausgeglichen' : 'Abweichung';
  $('balance-icon').textContent = summary.balanced ? '✓' : '!';
  $('balance-icon').style.color = summary.balanced ? '#168b65' : '#b74327';
  rows.forEach((row, i) => {
    const compartment = run.model.compartments[i], modules = frame.modules.filter(m => m.compartment === i);
    const pools = run.model.places.flatMap((p, place) => p.compartment === compartment.id ? [`${frame.marking[place]} ${translate(p.species)}`] : []);
    row.amount.textContent = pools.join(' · ') || 'Keine freien Mengenpools';
    row.status.textContent = modules.length ? modules.map(m => translate(run.model.symbols[m.symbol])).join(', ') : 'kein Modul';
    row.status.className = `module-status ${modules.some(m => ['open', 'active'].includes(run.model.symbols[m.symbol])) ? 'active' : modules.some(m => run.model.symbols[m.symbol] === 'closed') ? 'closed' : ''}`;
  });
  $('previous').disabled = frameIndex === 0; $('next').disabled = frameIndex === run.frames.length - 1;
  drawScene(); drawHistory();
}
function project(position) {
  const paddingX = Math.min(115, canvasWidth * .20), paddingY = 75;
  const spanX = Math.max(1, world.maxX - world.minX), spanY = Math.max(1, world.maxY - world.minY);
  return [paddingX + (position[0] - world.minX) / spanX * (canvasWidth - 2 * paddingX),
    canvasHeight - paddingY - (position[1] - world.minY) / spanY * (canvasHeight - 2 * paddingY)];
}
function drawScene() {
  if (!run) return;
  const [ctx, width, height] = fit(scene); canvasWidth = width; canvasHeight = height;
  ctx.clearRect(0, 0, width, height);
  for (let x = 18; x < width; x += 24) for (let y = 12; y < height; y += 24) {
    ctx.fillStyle = '#1c3840'; ctx.beginPath(); ctx.arc(x, y, .7, 0, Math.PI * 2); ctx.fill();
  }
  const frame = run.frames[frameIndex], points = run.model.compartments.map(c => project(c.position));
  const radius = Math.max(26, Math.min(44, width / 13));
  run.model.routes.forEach((route, i) => {
    const start = points[run.model.compartments.findIndex(c => c.id === route.source)], end = points[run.model.compartments.findIndex(c => c.id === route.target)];
    const dx = end[0] - start[0], dy = end[1] - start[1], length = Math.hypot(dx, dy);
    if (length < 1) return;
    const ux = dx / length, uy = dy / length;
    const a = [start[0] + ux * (radius + 12), start[1] + uy * (radius + 12)], b = [end[0] - ux * (radius + 14), end[1] - uy * (radius + 14)];
    ctx.strokeStyle = palette[i % palette.length] + '50'; ctx.lineWidth = 1; ctx.setLineDash([3, 6]);
    ctx.beginPath(); ctx.moveTo(...a); ctx.lineTo(...b); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = palette[i % palette.length] + 'a0';
    ctx.beginPath(); ctx.moveTo(...b); ctx.lineTo(b[0] - ux * 8 - uy * 3, b[1] - uy * 8 + ux * 3); ctx.lineTo(b[0] - ux * 8 + uy * 3, b[1] - uy * 8 - ux * 3); ctx.closePath(); ctx.fill();
    const product = run.model.transitions.flatMap(t => t.outputs ?? []).find(output => output.route === route.id);
    const place = product && run.model.places.find(p => p.id === product.place);
    ctx.font = '9px "Segoe UI", Arial'; ctx.textAlign = 'center'; ctx.fillStyle = '#86a6ac';
    ctx.fillText(place ? translate(place.species) : route.id, (a[0] + b[0]) / 2 + uy * 17, (a[1] + b[1]) / 2 - ux * 17);
  });
  const next = run.frames[frameIndex + 1], byId = new Map((next?.particles ?? []).map(p => [p.id, p]));
  const alpha = playing && next && !reducedMotion.matches ? Math.min(1, (playhead - frame.tick) / (next.tick - frame.tick)) : 0;
  const visible = frame.particles.slice(0, 2000);
  for (const particle of visible) {
    const following = byId.get(particle.id);
    const position = following && alpha > 0 ? particle.position.map((value, d) => value + (following.position[d] - value) * alpha) : particle.position;
    const [x, y] = project(position), color = speciesColor(run.model.places[particle.place].species, particle.route);
    ctx.shadowColor = color; ctx.shadowBlur = 12; ctx.fillStyle = color; ctx.beginPath(); ctx.arc(x, y, 3.3, 0, Math.PI * 2); ctx.fill(); ctx.shadowBlur = 0;
  }
  run.model.compartments.forEach((compartment, i) => {
    const [x, y] = points[i], color = palette[i % palette.length], modules = frame.modules.filter(m => m.compartment === i);
    const active = modules.some(m => ['open', 'active'].includes(run.model.symbols[m.symbol]));
    ctx.fillStyle = '#17353c'; ctx.strokeStyle = color + (active ? 'c0' : '60'); ctx.lineWidth = 1;
    ctx.beginPath(); ctx.arc(x, y, radius + 8, 0, Math.PI * 2); ctx.stroke();
    ctx.beginPath(); ctx.arc(x, y, radius, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    ctx.fillStyle = color; ctx.textAlign = 'center'; ctx.font = `500 ${width < 500 ? 21 : 27}px "Segoe UI", Arial`; ctx.fillText(compartment.id, x, y + 2);
    ctx.fillStyle = '#8aaeb0'; ctx.font = '8px "Segoe UI", Arial';
    ctx.fillText(modules.length ? translate(run.model.symbols[modules[0].symbol]) : 'Kompartiment', x, y + 18);
    ctx.fillStyle = '#b8cbcc'; ctx.font = '8px "Segoe UI", Arial'; ctx.fillText(`KOMPARTIMENT ${compartment.id}`, x, y < height / 2 ? y - radius - 15 : y + radius + 26);
  });
  $('particle-note').textContent = frame.particles.length > 2000 ? `${visible.length} von ${frame.particles.length} Paketen dargestellt` : 'Jeder Punkt ist ein Transportpaket';
}
function drawHistory() {
  if (!run) return;
  const [ctx, width, height] = fit(history); ctx.clearRect(0, 0, width, height);
  const left = 27, right = width - 8, top = 8, bottom = height - 24;
  const first = run.frames[0].tick, last = run.frames.at(-1).tick;
  const max = series.reduce((limit, s) => s.totals.reduce((value, t) => Math.max(value, t.free), limit), 2);
  const x = tick => left + (tick - first) / Math.max(1, last - first) * (right - left), y = value => bottom - value / max * (bottom - top);
  ctx.font = '8px "Segoe UI", Arial'; ctx.textAlign = 'right';
  for (let i = 0; i <= 2; i++) {
    const value = max * i / 2; ctx.strokeStyle = '#edf1f2'; ctx.lineWidth = 1; ctx.beginPath(); ctx.moveTo(left, y(value)); ctx.lineTo(right, y(value)); ctx.stroke();
    ctx.fillStyle = '#a0afb4'; ctx.fillText(String(Math.round(value)), left - 10, y(value) + 3);
  }
  run.model.species.forEach((name, species) => {
    ctx.strokeStyle = speciesColor(name, species, plotPalette); ctx.lineWidth = 1.6; ctx.beginPath();
    run.frames.forEach((frame, i) => {
      const px = x(frame.tick), py = y(series[i].totals[species].free);
      if (i === 0) ctx.moveTo(px, py); else { ctx.lineTo(px, y(series[i - 1].totals[species].free)); ctx.lineTo(px, py); }
    }); ctx.stroke();
  });
  ctx.strokeStyle = '#356a6960'; ctx.setLineDash([3, 4]); ctx.beginPath(); ctx.moveTo(x(run.frames[frameIndex].tick), top); ctx.lineTo(x(run.frames[frameIndex].tick), bottom); ctx.stroke(); ctx.setLineDash([]);
  ctx.fillStyle = '#91a3aa'; ctx.textAlign = 'center';
  for (let i = 0; i <= 4; i++) { const tick = first + (last - first) * i / 4; ctx.fillText(`${format(tick * run.manifest.tick_seconds)} s`, x(tick), height - 6); }
}
function animate(timestamp) {
  if (playing && run) {
    const elapsed = Math.min((timestamp - lastTime) / 1000, .15);
    playhead += elapsed * Number($('speed').value) / run.manifest.tick_seconds;
    const nextIndex = playbackIndex(run.frames, playhead);
    if (nextIndex !== frameIndex) { frameIndex = nextIndex; render(); }
    else drawScene();
    if (playhead >= run.frames.at(-1).tick) { pause(); render(); }
  }
  lastTime = timestamp; requestAnimationFrame(animate);
}
$('play').addEventListener('click', () => {
  if (!run) return;
  if (playing) { pause(); render(); return; }
  if (frameIndex === run.frames.length - 1) select(0);
  playing = true; lastTime = performance.now(); $('play').setAttribute('aria-pressed', 'true');
  $('play-text').textContent = 'Pause'; $('play-icon').textContent = 'Ⅱ'; $('record-label').textContent = 'Wiedergabe läuft';
});
$('restart').addEventListener('click', () => { pause(); select(0); });
$('previous').addEventListener('click', () => { pause(); select(frameIndex - 1); });
$('next').addEventListener('click', () => { pause(); select(frameIndex + 1); });
$('timeline').addEventListener('input', () => { pause(); select(Number($('timeline').value)); });
$('import-file').addEventListener('change', async event => {
  const file = event.target.files?.[0]; if (!file) return;
  try { if (file.size > 20000000) throw new Error('Datei größer als 20 MB. Bitte weniger Zustände exportieren.'); loadRun(JSON.parse(await file.text())); }
  catch (failure) { error(`Import fehlgeschlagen: ${failure.message}`); }
  event.target.value = '';
});
new ResizeObserver(() => { if (run) { drawScene(); drawHistory(); } }).observe(document.querySelector('.scene-panel'));
window.addEventListener('resize', () => { if (run) { drawScene(); drawHistory(); } });
requestAnimationFrame(animate);
try {
  const response = await fetch('./sample-run.json');
  if (!response.ok) throw new Error('Die Beispieldatei fehlt.');
  loadRun(await response.json());
} catch (failure) { error(`Kein Lauf geladen: ${failure.message} Starte tools/run_demo.py oder importiere eine native Aufzeichnung.`); }
