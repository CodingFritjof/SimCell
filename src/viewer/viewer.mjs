import { validateRun, summarizeFrame, playbackIndex } from './run-data.mjs';
import { compartmentFields, applyCompartmentEdits, modelSummary } from './model-editor.mjs';
import {simulationFacts, particleList, inspectParticle} from './simulation-info.mjs';
import {hasFields,fieldUnit,domainConcentration,siteField,fieldEntries,fieldTotals} from './field-data.mjs';
import {createFieldView} from './field-view.mjs';

const $ = id => document.getElementById(id);
const palette = ['#6ce3bd', '#f6bf6b', '#bdadff', '#7dc8ed', '#eaa4b3', '#bfdc78', '#ed9981', '#e399db'];
const plotPalette = ['#3aa588', '#d59a40', '#9c86d2', '#579ac0', '#ce8291', '#91ae55', '#d37156', '#b96bae'];
const speciesColor = (species, i, colors = palette) => colors[({ signal:0, protein:1, inhibitor:2, precursor:3, waste:4, energy:5, glucose:5, proinsulin:3, insulin:6, tracer:4 })[species] ?? i % colors.length];
const translate = word => ({ open:'offen', closed:'gehemmt', resting:'inaktiv', active:'aktiv', responding:'antwortet', signal:'Signal', protein:'Protein', inhibitor:'Inhibitor', precursor:'Vorstufe', waste:'Reststoff', energy:'Energie', glucose:'Glukose', proinsulin:'Proinsulin', insulin:'Insulin', tracer:'Marker' })[word] ?? word;
const format = number => number.toLocaleString('de-DE', { maximumFractionDigits:2, minimumFractionDigits:2 });
const detailFormat = number => Math.abs(number) > 0 && Math.abs(number) < .01 ? number.toLocaleString('de-DE', {notation:'scientific', maximumSignificantDigits:4}) : format(number);
let run, frameIndex = 0, playing = false, playhead = 0, lastTime = 0, series = [], world;
let rows = [], canvasWidth = 0, canvasHeight = 0;
let liveAvailable = false, liveActive = false, liveConnected = false, liveBusy = false, polling = false;
let liveEvent, liveSerial = -1, liveGeneration = -1, liveModelHash = '';
let liveInstance = '';
let exampleCatalog = [], exampleLoading = false, selectedCompartmentId = '', nodeTargets = [], editorContext;
const presetHashes = new Map();
let particleTargets = [], selectedParticleId = null;
const scene = $('scene'), history = $('history');
const reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
const classicCopy = Object.fromEntries(['mechanism-note','point-explanation','model-limits-note'].map(id=>[id,$(id).textContent]));
let displayCache = new WeakMap();
const fieldView = createFieldView({onChange:()=>render(),translate,color:speciesColor});
const frameCost = frame => frame.particles.length+frame.modules.length+fieldEntries(frame);
function displaySummary(frame) {
  if(displayCache.has(frame))return displayCache.get(frame);
  const value=summarizeFrame(run,frame);
  if(hasFields(run))value.domains=run.manifest.field_layout.domains.map((_,d)=>run.manifest.field_layout.fields.map((_,f)=>domainConcentration(run,frame,d,f)));
  displayCache.set(frame,value);return value;
}

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}
function error(message) { $('error').textContent = message; $('error').hidden = !message; }
function nativeError(message){
  if(message.includes('domain boundary must align'))return 'Die Raumgrenzen müssen auf Gitterkanten liegen. Zur Verfeinerung eignet sich beispielsweise die doppelte Gitterauflösung.';
  if(message.includes('process location outside'))return 'Der Prozessort liegt nach der Änderung außerhalb seines Stoffraums.';
  return message;
}
function dialogError(message) { $('compartment-error').textContent = message; $('compartment-error').hidden = !message; }
function moduleStatus(modules) {
  const names = modules.map(m => run.model.symbols[m.symbol]);
  return names.includes('closed') ? 'closed' : names.includes('open') ? 'open' : names.includes('active') ? 'active' : names.includes('responding') ? 'responding' : names[0];
}
function pause() {
  playing = false; $('play').setAttribute('aria-pressed', 'false');
  $('play-text').textContent = 'Abspielen'; $('play-icon').textContent = '▶\uFE0E';
  $('play-icon').classList.remove('pause');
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
function loadRun(recording) {
  const candidate = validateRun(recording);
  pause(); run = candidate; frameIndex = 0; playhead = run.frames[0].tick;
  displayCache = new WeakMap();fieldView.load(run);
  if(hasFields(run)){
    $('mechanism-note').textContent='Die Kreise sind Prozessorte in gemeinsamen physikalischen Stoffräumen. Produzenten geben Stoff in den Raum ab; Konzentrationssensoren lesen die lokale oder ausdrücklich gemittelte Konzentration. Membranen begrenzen den passiven Austausch. Die Kreisgröße bleibt grafisch.';
    $('point-explanation').textContent='Die Farbkarte zeigt native Konzentrationen in einer echten z-Schicht. Einzelne Punkte sind explizite gerichtete Mengenpakete, etwa Vesikel; sie können angeklickt werden. Der Feldsolver bewegt keine gezeichneten Einzelmoleküle.';
    $('model-limits-note').textContent='Gemischte Räume sind überall gleich konzentriert; räumliche Räume besitzen lokale Feldwerte. Freie Feldmengen, reagierende Stoffe und Transportpakete werden getrennt bilanziert. Die Mengenauflösung beträgt 10⁻⁶ Moleküle; sie ist keine Zusage biologischer Genauigkeit.';
  }else for(const[id,text]of Object.entries(classicCopy))$(id).textContent=text;
  selectedParticleId = null;
  $('info-species').replaceChildren(element('option', '', 'Alle Stoffe')); $('info-species').firstChild.value = '';
  for (const species of run.model.species) { const option = element('option', '', translate(species)); option.value = species; $('info-species').append(option); }
  $('info-transport').value = '';
  const diffusionRoutes = run.model.routes.filter(route => route.kind === 'diffusion').length;
  $('diffusion-explanation').textContent = hasFields(run) ? 'Felddiffusion tauscht Mengen zwischen benachbarten Volumina aus. Ohne konfigurierte Permeabilität bleibt eine Membran für diesen Stoff geschlossen. Aktiver Export und expliziter Vesikeltransport sind getrennte Prozesse.' : diffusionRoutes ?
    `Dieses Modell hat ${diffusionRoutes} Diffusionswege. Ein Molekül kann weit von den Kreisen entfernt sein: Es bleibt seinem vorgegebenen Ziel zugeordnet und wird erst innerhalb dessen 3D-Zielradius aufgenommen. Am äußeren Modellquader wird es reflektiert. Die gestrichelte Verbindung ist keine Führungsschiene.` :
    'Dieses Modell verwendet gerichteten Transport. Die Pakete bewegen sich entlang ihrer definierten Wege und kommen nach der im Kern berechneten Reisezeit an.';
  $('scene-title').textContent = hasFields(run)?'Stoffräume & Prozessorte':run.model.compartments.length === 3 ? 'Drei Kompartimente' : `${run.model.compartments.length} Kompartimente`;
  $('state-title').textContent=hasFields(run)?'Prozessorte':'Kompartimente';
  $('timeline').max = String(run.frames.length - 1);
  $('timeline').disabled = false;
  for (const id of ['play', 'restart', 'previous', 'next']) $(id).disabled = false;
  $('end-time').textContent = `${format(run.frames.at(-1).tick * run.manifest.tick_seconds)} s`;
  $('compartments').replaceChildren(); rows = [];
  if (!run.model.compartments.some(c => c.id === selectedCompartmentId)) selectedCompartmentId = '';
  document.querySelector('.simulation-grid').classList.toggle('dense', run.model.compartments.length > 6);
  run.model.compartments.forEach(compartment => {
    const row = element('button', 'compartment-row'); row.type = 'button';
    row.setAttribute('aria-label', `Kompartiment ${compartment.id} bearbeiten`);
    row.addEventListener('click', () => openCompartment(compartment.id));
    row.append(element('span', 'compartment-token', compartment.id));
    const text = element('span');
    const description = run.model.places.filter(p => p.compartment === compartment.id).map(p => translate(p.species)).join(', ');
    text.append(element('span', 'compartment-name', hasFields(run)?`Ort ${compartment.id} · ${compartment.domain}`:`Kompartiment ${compartment.id}`));
    const amount = element('span', 'compartment-amount', description); text.append(amount); row.append(text);
    const status = element('span', 'module-status', '—'); row.append(status); $('compartments').append(row);
    rows.push({ amount, status, node:row });
  });
  $('legend').replaceChildren();
  (hasFields(run)?run.manifest.field_layout.fields.map(f=>run.model.species[f.species]):run.model.species).forEach((species, i) => {
    const item = element('span', '', translate(species)), dot = element('i');
    dot.style.setProperty('--color', speciesColor(species, i, plotPalette)); item.prepend(dot); $('legend').append(item);
  });
  const info = run.manifest;
  const metadata = [ ['Modell', run.model.name], ['Modellkennung', info.model_hash], ['Engine', info.engine.version],
    ['Revision', info.engine.revision], ['Ausführungsprofil', info.profile], ['Compiler / System', `${info.engine.compiler} / ${info.engine.platform}`],
    ['Zufallsschlüssel', String(info.seed)], ['Tickdauer', `${info.tick_seconds} s`], ['Zustandsbilder', String(run.frames.length)],
    ['Ergebniskennung', run.metrics?.final_state_hash ?? 'nicht angegeben'] ];
  $('manifest').replaceChildren();
  for (const [label, value] of metadata) {
    const dd = element('dd', '', String(value ?? 'nicht angegeben')); if (label === 'Zustandsbilder') dd.id = 'frame-count';
    $('manifest').append(element('dt', '', label), dd);
  }
  series = run.frames.map(displaySummary);
  const positions = run.model.compartments.map(c => c.position);
  // Fixed projection for the entire recording. Position data are supplied by the native core.
  world = { minX:Infinity, maxX:-Infinity, minY:Infinity, maxY:-Infinity };
  const include = p => { world.minX = Math.min(world.minX, p[0]); world.maxX = Math.max(world.maxX, p[0]); world.minY = Math.min(world.minY, p[1]); world.maxY = Math.max(world.maxY, p[1]); };
  positions.forEach(include);
  if(hasFields(run)){include(run.manifest.field_layout.min);include(run.manifest.field_layout.max);}
  run.frames.forEach(frame => frame.particles.slice(0, 2000).forEach(p => include(p.position)));
  error(''); render();
}
function updateLiveControls() {
  $('return-live').hidden = !liveAvailable || liveActive;
  $('stop').hidden = !liveActive;
  $('live-editor').hidden = !liveActive;
  $('live-history-note').hidden = !liveActive;
  $('example-toolbar').hidden = !liveActive;
  $('compartment-hint').textContent = liveActive ? 'KLICK ZUM BEARBEITEN' : 'DIESER TICK';
  for (const row of rows) row.node.disabled = !liveActive || liveBusy || !liveConnected;
  scene.classList.toggle('editable', liveActive && liveConnected && !liveBusy);
  $('restart').textContent = liveActive ? 'Neu' : '↶';
  $('restart').classList.toggle('reset-button', liveActive);
  if (!liveActive) {
    $('restart').title = 'Zum Anfang der Aufzeichnung'; $('restart').setAttribute('aria-label', 'Zum Anfang der Aufzeichnung');
    $('mode-description').textContent = 'Diese Ansicht spielt eine native Aufzeichnung ab. Die Wiedergabesteuerung verändert keinen laufenden Kern. Zur Live-Simulation kehrt zur bestehenden nativen Sitzung zurück.';
    return;
  }
  if (!liveEvent || !run) return;
  const session = liveEvent.session, tick = liveEvent.state.tick;
  const running = session.status === 'running', unavailable = liveBusy || !liveConnected;
  $('example-model').disabled = unavailable || exampleLoading || !exampleCatalog.length;
  $('reload-example').disabled = unavailable || exampleLoading || $('example-model').value === 'custom';
  for (const id of ['compartment-apply-dose', 'compartment-apply-model']) $(id).disabled = unavailable || running || session.status === 'error';
  $('play-text').textContent = running ? 'Pause' : tick === 0 ? 'Start' : 'Fortsetzen';
  $('play-icon').textContent = running ? 'Ⅱ' : '▶\uFE0E';
  $('play-icon').classList.toggle('pause', running);
  $('play').setAttribute('aria-pressed', String(running));
  $('play').disabled = unavailable || session.status === 'error';
  $('stop').disabled = unavailable || ['ready', 'stopped', 'error'].includes(session.status);
  $('restart').disabled = unavailable;
  $('previous').disabled = unavailable || tick <= session.earliest_tick;
  $('next').disabled = unavailable || running || session.status === 'error';
  $('timeline').disabled = unavailable || session.status === 'error';
  $('timeline').min = String(session.earliest_tick); $('timeline').max = String(session.frontier_tick); $('timeline').value = String(tick);
  $('speed').disabled = unavailable; $('speed').value = String(session.speed);
  $('end-time').textContent = `${format(session.frontier_tick * run.manifest.tick_seconds)} s`;
  $('live-history-note').textContent = `Echte Kernhistorie ab ${format(session.earliest_tick * run.manifest.tick_seconds)} s · Zurückspulen pausiert. Fortsetzen ohne Änderung wiederholt auch die damaligen Eingaben.`;
  $('playback-caption').textContent = liveConnected ? 'Steuerung des C++-Kerns' : 'Verbindung unterbrochen';
  $('history-note').textContent = hasFields(run)?`Konzentration im Domainmittel (${fieldUnit(run)}). Lücken bedeuten fehlende Anzeigebilder.`:'Freie Moleküle an empfangenen Zeitgrenzen. Lücken bedeuten übersprungene Anzeigebilder.';
  const label = {ready:'Kern bereit', running:'Simulation läuft', paused:'Simulation pausiert', stopped:'Simulation gestoppt', error:'Fehler im Kern'}[session.status];
  $('record-label').textContent = liveConnected ? label : 'Kern nicht erreichbar';
  $('mode-description').textContent = 'Start, Pause, Stop, Einzelschritt und Zurückspulen steuern den eigenständigen C++-Prozess. Python transportiert Befehle und Zustände; die Simulationsuhr und Berechnung bleiben im Kern. Der Kern läuft auch ohne offenen Browser weiter.';
  for (const id of ['dose-place', 'dose-delta', 'apply-dose', 'apply-model', 'model-json']) $(id).disabled = unavailable || running || session.status === 'error';
  $('save-checkpoint').disabled = unavailable || session.status === 'error';
  $('edit-note').textContent = running ? 'Zum Bearbeiten zuerst pausieren.' : 'Mengenänderungen wirken an dieser Zeitgrenze. Ein neues Modell setzt den Lauf zurück.';
  $('restart').title = 'Simulation und Historie zurücksetzen'; $('restart').setAttribute('aria-label', 'Simulation und Historie zurücksetzen');
}
function receiveLive(event, force = false) {
  if (event?.format !== 'simcell.live.v1' || !Number.isSafeInteger(event.serial) || !event.session || !event.state) throw new Error('Ungültiger Live-Zustand.');
  if (event.instance_id && event.instance_id !== liveInstance) {
    liveInstance = event.instance_id; liveSerial = -1; liveModelHash = ''; liveGeneration = -1;
  }
  if (event.serial < liveSerial || (event.serial === liveSerial && !force)) { updateLiveControls(); return; }
  if (liveGeneration !== -1 && liveGeneration !== event.session.generation) selectedParticleId = null;
  const candidate = { format:'simcell.run.v1', model:event.model ?? run?.model, manifest:event.manifest, frames:[event.state] };
  validateRun(candidate);
  liveEvent = {...event, model:candidate.model}; liveSerial = event.serial;
  if (!liveActive) { updateLiveControls(); return; }
  const newModel = liveModelHash !== event.manifest.model_hash;
  if (newModel || !run) {
    loadRun(candidate);
    $('model-json').value = JSON.stringify(candidate.model, null, 2);
    $('dose-place').replaceChildren();
    for (const place of candidate.model.places) $('dose-place').append(element('option', '', place.id));
    for (const option of $('dose-place').options) option.value = option.textContent;
    $('dose-place').value = candidate.model.places.find(p => p.id.includes('inhibitor'))?.id ?? candidate.model.places[0]?.id ?? '';
    $('dose-form').hidden = !candidate.model.places.length;
  } else {
    if (liveGeneration !== event.session.generation) run.frames = run.frames.filter(f => f.tick <= event.state.tick);
    run.frames = run.frames.filter(f => f.tick >= event.session.earliest_tick && f.tick <= event.session.frontier_tick && f.tick !== event.state.tick);
    run.frames.push(event.state); run.frames.sort((a, b) => a.tick - b.tick);
    let entries = run.frames.reduce((sum, f) => sum + frameCost(f), 0);
    while (run.frames.length > 1201 || (run.frames.length > 1 && entries > 200000)) {
      const current = run.frames.findIndex(f => f.tick === event.state.tick);
      const removed = current < run.frames.length / 2 ? run.frames.pop() : run.frames.shift();
      entries -= frameCost(removed);
    }
    frameIndex = run.frames.findIndex(f => f.tick === event.state.tick);
    series = run.frames.map(displaySummary);
    // Expand only from native coordinates; no spatial calculation is performed here.
    if(!hasFields(run))event.state.particles.slice(0, 2000).forEach(p => {
      world.minX = Math.min(world.minX, p.position[0]); world.maxX = Math.max(world.maxX, p.position[0]);
      world.minY = Math.min(world.minY, p.position[1]); world.maxY = Math.max(world.maxY, p.position[1]);
    });
    render();
  }
  liveGeneration = event.session.generation; liveModelHash = event.manifest.model_hash;
  updateExampleInfo();
  if (event.session.error) error(`Kernfehler: ${event.session.error}`);
  updateLiveControls();
}
async function sendLive(op, options = {}) {
  if (liveBusy || !liveActive) return null;
  liveBusy = true; error(''); updateLiveControls();
  try {
    const response = await fetch('/api/command', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({op, ...options})});
    const event = await response.json();
    if (event.state) receiveLive(event);
    if (!response.ok || !event.ok) throw new Error(event.error ?? 'Der Kern hat den Befehl abgelehnt.');
    return event;
  } catch (failure) { error(nativeError(failure.message)); return null; }
  finally { liveBusy = false; updateLiveControls(); }
}
async function pollLive() {
  if (polling) return;
  polling = true;
  try {
    const response = await fetch('/api/state', {cache:'no-store'}), value = await response.json();
    if (!response.ok) throw new Error(value.error ?? 'Gateway nicht erreichbar.');
    const recovered = !liveConnected; liveConnected = true;
    if (recovered) error(''); receiveLive(value, recovered);
  } catch (failure) { liveConnected = false; if (liveActive) error(`Verbindung unterbrochen: ${failure.message}`); updateLiveControls(); }
  finally { polling = false; }
}
function download(name, value) {
  const url = URL.createObjectURL(new Blob([JSON.stringify(value, null, 2) + '\n'], {type:'application/json'}));
  const link = element('a'); link.href = url; link.download = name; link.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
}
function updateExampleInfo() {
  if (!liveActive || !run) return;
  const current = exampleCatalog.find(item => presetHashes.get(item.id) === liveEvent.manifest.model_hash);
  if (!exampleLoading) $('example-model').value = current?.id ?? 'custom';
  const count = modelSummary(run.model);
  $('example-counts').textContent = hasFields(run)?`${count.compartments} Prozessorte · ${run.manifest.field_layout.domains.length} Räume · ${run.manifest.field_layout.voxel_node.length} Voxel · ${count.transitions} Reaktionen`:`${count.compartments} Kompartimente · ${count.places} Mengenpools · ${count.transitions} Reaktionen · ${count.routes} Wege`;
  $('example-description').textContent = current?.description ?? 'Eigene Modellparameter. Aktives Modell im JSON-Editor herunterladen, um es zu behalten.';
}
async function loadExamples() {
  try {
    const response = await fetch('/api/examples', {cache:'no-store'}), value = await response.json();
    if (!response.ok || value.format !== 'simcell.examples.v1' || !Array.isArray(value.examples)) throw new Error('Beispielkatalog fehlt.');
    exampleCatalog = value.examples;
    for (const item of exampleCatalog) {
      const option = element('option', '', item.name); option.value = item.id; $('example-model').append(option);
    }
    if (value.initial_example_id && value.initial_model_hash === liveEvent.manifest.model_hash) presetHashes.set(value.initial_example_id, value.initial_model_hash);
    updateExampleInfo(); updateLiveControls();
  } catch (failure) { error(`Beispiele nicht verfügbar: ${failure.message}`); }
}
async function selectExample(identifier) {
  if (identifier === 'custom' || exampleLoading || liveBusy) return;
  exampleLoading = true; updateLiveControls();
  try {
    const response = await fetch(`/api/examples/${encodeURIComponent(identifier)}`, {cache:'no-store'});
    const model = await response.json(); if (!response.ok) throw new Error(model.error ?? 'Beispiel fehlt.');
    if (liveEvent.session.status === 'running' && !await sendLive('pause')) return;
    if (liveEvent.session.status === 'error' && !await sendLive('reset')) return;
    const result = await sendLive('model', {model});
    if (result) { presetHashes.set(identifier, result.manifest.model_hash); selectedCompartmentId = ''; }
  } catch (failure) { error(failure.message); }
  finally { exampleLoading = false; updateExampleInfo(); updateLiveControls(); drawScene(); }
}
function numericField(container, label, value, attributes) {
  const wrapper = element('label', 'number-field', label), input = element('input');
  input.type = 'number'; input.required = true; input.value = String(value);
  for (const [key, val] of Object.entries(attributes)) input.setAttribute(key, String(val));
  wrapper.append(input); container.append(wrapper); return input;
}
async function openCompartment(identifier) {
  if (!liveActive || liveBusy || !liveConnected) return;
  if (liveEvent.session.status === 'running' && !await sendLive('pause')) return;
  // Capture an acknowledged, paused native boundary rather than a sampled running frame.
  const result = await sendLive('status'); if (!result) return;
  selectedCompartmentId = identifier; populateCompartment();
  if (!$('compartment-dialog').open) $('compartment-dialog').showModal();
  render();
}
function populateCompartment() {
  const model = liveEvent.model;
  if (!model.compartments.some(c => c.id === selectedCompartmentId)) { $('compartment-dialog').close(); return; }
  editorContext = {hash:liveEvent.manifest.model_hash, generation:liveEvent.session.generation,
    tick:liveEvent.state.tick, instance:liveInstance, state:JSON.stringify(liveEvent.state), model:structuredClone(model), doses:[], fieldDoses:[], fields:[]};
  $('compartment-title').textContent = `Kompartiment ${selectedCompartmentId}`;
  $('compartment-note').textContent = `Kern pausiert bei Tick ${editorContext.tick}. Schließen lässt ihn pausiert; mit Start/Fortsetzen läuft er weiter.`;
  dialogError(''); $('compartment-dose-result').textContent = '';
  $('compartment-pools').replaceChildren();
  $('compartment-field-pools').replaceChildren();$('compartment-field-pools').hidden=!hasFields(run);$('compartment-domain-note').hidden=!hasFields(run);
  $('compartment-dose-note').textContent=hasFields(run)?'Stofffelder als Konzentration, separate Mengenpools als Molekülzahlen. Der Kern bucht die Änderung als äußere Zugabe oder Entnahme.':'Absolute Molekülzahlen. Reagierende und reisende Mengen bleiben erhalten.';
  $('compartment-space-note').textContent=hasFields(run)?'Raumgrenzen müssen auf Gitterkanten liegen. Das zugängliche Volumen folgt aus der Geometrie abzüglich der Innenräume und bestimmt die Konzentration. Räumliche Exportorte müssen an ihrer Membran liegen.':'Die Ansicht zeigt x/y. Der Transport nutzt auch z. Volumen ist derzeit ein Metadatum und ändert keine Reaktionsraten.';
  if(hasFields(run)){
    const i=model.compartments.findIndex(c=>c.id===selectedCompartmentId),layout=run.manifest.field_layout,comp=model.compartments[i];
    const domain=layout.domains.find(d=>d.id===comp.domain);
    $('compartment-domain-note').textContent=`Stoffraum ${comp.domain} · zugängliches Volumen ${detailFormat(domain.volume_um3)} µm³ · ${domain.mode==='mixed'?'gut durchmischt: Änderungen wirken im gemeinsamen Raum':'räumlich: aktuelle Mengenänderungen gelten an diesem Prozessort'}. Die Anfangsmengen und Raumparameter unten gelten nach einem Neustart.`;
    layout.fields.forEach((f,index)=>{const value=siteField(run,liveEvent.state,i,index);const input=numericField($('compartment-field-pools'),`${translate(model.species[f.species])} · aktuelle Konzentration (${fieldUnit(run)})`,value.concentration,{min:0,step:'any','data-domain':comp.domain,'data-field-species':model.species[f.species]});editorContext.fieldDoses.push({input,field:index,compartment:i,domain:comp.domain,species:model.species[f.species],position:comp.position});});
  }
  model.places.forEach((place, i) => {
    if (place.compartment !== selectedCompartmentId) return;
    const input = numericField($('compartment-pools'), `${translate(place.species)} · ${place.id}`, liveEvent.state.marking[i], {min:0, max:Number.MAX_SAFE_INTEGER, step:1, 'data-place':place.id});
    editorContext.doses.push({input, index:i, place:place.id});
  });
  for (const group of ['initial', 'reactions', 'guards', 'space', 'transport']) $('fields-' + group).replaceChildren();
  for (const field of compartmentFields(model, selectedCompartmentId)) {
    const attributes = {step:field.integer ? 1 : 'any', 'data-field':field.key};
    if (field.min !== undefined) attributes.min = field.min;
    if (field.max !== undefined) attributes.max = field.max;
    let input;
    if(field.choices){const label=element('label','number-field',field.label);input=element('select');input.setAttribute('data-field',field.key);field.choices.forEach((v,i)=>{const option=element('option','',field.choiceLabels?.[i]??v);option.value=v;input.append(option);});input.value=field.value;label.append(input);$('fields-'+field.group).append(label);}
    else input = numericField($('fields-' + field.group), field.label, field.value, attributes);
    editorContext.fields.push({input, key:field.key, value:field.value});
  }
  for (const group of ['initial', 'reactions', 'guards', 'space', 'transport']) {
    if (!$('fields-' + group).children.length) $('fields-' + group).append(element('p', 'dialog-note', 'Keine vorhandenen Parameter.'));
  }
}
function editorCurrent() {
  const valid = liveActive && liveConnected && !liveBusy && editorContext && liveInstance === editorContext.instance &&
    liveEvent.manifest.model_hash === editorContext.hash && liveEvent.session.generation === editorContext.generation &&
    liveEvent.state.tick === editorContext.tick && JSON.stringify(liveEvent.state) === editorContext.state && liveEvent.session.status !== 'running';
  if (!valid) dialogError('Der Kernzustand hat sich geändert. Dialog schließen und erneut öffnen.');
  return valid;
}
function select(index) {
  frameIndex = Math.max(0, Math.min(run.frames.length - 1, index));
  playhead = run.frames[frameIndex].tick; render();
}
function render() {
  if (!run) return;
  const frame = run.frames[frameIndex], summary = series[frameIndex], time = frame.tick * run.manifest.tick_seconds;
  if ($('frame-count')) $('frame-count').textContent = String(run.frames.length);
  $('sim-time').textContent = format(time); $('tick-label').textContent = `Tick ${frame.tick} von ${run.frames.at(-1).tick}`;
  $('current-time').textContent = `${format(time)} s`;
  const fields=hasFields(run);
  $('transport-metric-label').textContent=fields?'STOFFE IN GEMEINSAMEN RÄUMEN':'MOLEKÜLE UNTERWEGS';
  $('transport-unit').textContent=fields?'freie Feldmoleküle':'im Transport';
  $('transport-note').textContent=fields?`${summary.transit.toLocaleString('de-DE')} Moleküle in expliziten Transportpaketen`:'Positionen aus dem Simulationskern';
  $('transit-count').textContent=(fields?Number(fieldTotals(run,frame).reduce((a,b)=>a+b,0n))/run.manifest.field_layout.quanta_per_molecule:summary.transit).toLocaleString('de-DE',{maximumFractionDigits:4});
  $('timeline').value = String(frameIndex); $('timeline').setAttribute('aria-valuetext', `Tick ${frame.tick}, ${format(time)} Sekunden`);
  $('balance-status').textContent = summary.balanced ? 'Ausgeglichen' : 'Abweichung';
  $('balance-icon').textContent = summary.balanced ? '✓' : '!';
  $('balance-icon').style.color = summary.balanced ? '#168b65' : '#b74327';
  rows.forEach((row, i) => {
    const compartment = run.model.compartments[i], modules = frame.modules.filter(m => m.compartment === i);
    const pools = run.model.places.flatMap((p, place) => p.compartment === compartment.id ? [`${frame.marking[place]} ${translate(p.species)}`] : []);
    if(fields)run.manifest.field_layout.fields.forEach((f,index)=>{const value=siteField(run,frame,i,index);pools.push(`${translate(run.model.species[f.species])}: ${detailFormat(value.concentration)} ${fieldUnit(run)}`);});
    row.amount.textContent = pools.join(' · ') || 'Keine freien Mengenpools';
    const status = moduleStatus(modules);
    row.status.textContent = status ? translate(status) : 'kein Modul';
    row.status.title = [...new Set(modules.map(m => translate(run.model.symbols[m.symbol])))].join(', ') + ` · ${modules.length} Module`;
    row.status.className = `module-status ${status === 'closed' ? 'closed' : ['open', 'active', 'responding'].includes(status) ? 'active' : ''}`;
    row.node.classList.toggle('selected', compartment.id === selectedCompartmentId);
  });
  $('previous').disabled = frameIndex === 0; $('next').disabled = frameIndex === run.frames.length - 1;
  updateLiveControls();
  fieldView.refresh(run,frame,run.frames[frameIndex-1]);
  if(fields){const l=run.manifest.field_layout,d=l.domains[fieldView.domain];if(fieldView.historyMode==='export'){$('history-title').textContent=`Nettoexport · ${l.membranes[fieldView.membrane].id}`;$('history-note').textContent='Kumulierte Moleküle je Stoff seit Start. Positiv: innen → außen; negativ: außen → innen. Live-Lücken sind fehlende Anzeigebilder.';}else{$('history-title').textContent=`Konzentration · ${d.id}`;$('history-note').textContent=`Domainmittel in ${fieldUnit(run)} · ${d.mode==='mixed'?'gut durchmischt':'räumlich; lokale Sensorwerte können abweichen'}${liveActive?' · Lücken sind fehlende Anzeigebilder':''}.`;}}
  else $('history-title').textContent='Ankunft, Verarbeitung, Rückkopplung.';
  drawScene(); drawHistory(); updateSimulationInfo();
}
function updateSimulationInfo() {
  if (!run) return;
  const frame = run.frames[frameIndex];
  $('simulation-info-summary').textContent = `${frame.particles.length.toLocaleString('de-DE')} Pakete · Tick ${frame.tick}`;
  if (!$('simulation-info').open) return;
  const facts = simulationFacts(run, frame, series[frameIndex]);
  $('simulation-facts').replaceChildren();
  for (const [label, value] of [['Reaktionen gestartet', facts.firings], ['Reaktionen noch offen', facts.pendingReactions], ['L-Module', facts.modules], ['Gerichtete Pakete', facts.directed], ['Diffundierende Moleküle', facts.diffusing]]) {
    const item = element('div'); item.append(element('strong', '', value.toLocaleString('de-DE')), element('span', '', label)); $('simulation-facts').append(item);
  }
  $('simulation-amounts').replaceChildren();
  for (const total of facts.totals) {
    const row = element('tr'); const heading = element('th', '', translate(total.species)); heading.scope = 'row'; row.append(heading);
    for (const key of ['free', 'reacting', 'transit', 'actual']) row.append(element('td', '', total[key].toLocaleString('de-DE')));
    $('simulation-amounts').append(row);
  }
  const particle = selectedParticleId === null ? null : inspectParticle(run, frame, selectedParticleId);
  $('particle-empty').hidden = !!particle; $('particle-details').hidden = !particle;
  $('clear-particle').hidden = selectedParticleId === null;
  $('particle-title').textContent = selectedParticleId === null ? 'Ein Transportpaket genauer ansehen' : `Transportpaket #${selectedParticleId}`;
  $('particle-empty').textContent = selectedParticleId === null ? 'Noch kein Punkt ausgewählt.' : 'Dieses Paket ist im angezeigten Zustand nicht unterwegs. Es kann bereits angekommen oder an diesem Tick noch nicht gestartet sein.';
  if (particle) {
    const properties = [['Stoff / Menge', `${translate(particle.species)} · ${particle.amount.toLocaleString('de-DE')} ${particle.amount === 1 ? 'Molekül' : 'Moleküle'}`],
      ['Transport', particle.kind === 'diffusion' ? 'Diffusion · zufällige 3D-Bewegung' : 'Gerichtet · Paket auf festem Weg'],
      ['Herkunft → Ziel', `${particle.source} → ${particle.target}`], ['Weg / Zielpool', `${particle.route} · ${particle.pool}`],
      ['Position x / y / z', particle.position.map(detailFormat).join(' / ') + ' µm'], ['3D-Abstand zum Ziel', `${detailFormat(particle.distance)} µm`],
      ['Bisher unterwegs', particle.ageSeconds === null ? 'Im Export nicht angegeben' : `${format(particle.ageSeconds)} s`]];
    if (particle.kind === 'diffusion') properties.push(['Diffusion / Zielradius', `D = ${detailFormat(particle.diffusion)} µm²/s · ${detailFormat(particle.captureRadius)} µm`], ['Ankunft', 'Kein fester Termin; Aufnahme innerhalb des Zielradius an einer Tickgrenze.']);
    else properties.push(['Geplante Ankunft', particle.arrivalSeconds === null ? 'Im Export nicht angegeben' : `bei ${format(particle.arrivalSeconds)} s Simulationszeit`]);
    $('particle-details').replaceChildren();
    for (const [label, value] of properties) $('particle-details').append(element('dt', '', label), element('dd', '', value));
  }
  const list = particleList(run, frame, {species:$('info-species').value, kind:$('info-transport').value});
  $('particle-list-note').textContent = `${list.items.length} von ${list.matching.toLocaleString('de-DE')} passenden Paketen · ${facts.molecules.toLocaleString('de-DE')} Moleküle insgesamt unterwegs`;
  $('particle-list').replaceChildren();
  for (const p of list.items) {
    const route = run.model.routes[p.route], row = element('tr'); row.classList.toggle('selected', p.id === selectedParticleId);
    const cell = element('td'), button = element('button', 'particle-button', `#${p.id}`); button.type = 'button'; button.setAttribute('aria-label', `Transportpaket ${p.id} anzeigen`);
    button.addEventListener('click', () => selectParticle(p.id)); cell.append(button); row.append(cell,
      element('td', '', translate(run.model.places[p.place].species)), element('td', '', p.amount.toLocaleString('de-DE')),
      element('td', '', `${route.source} → ${route.target} · ${route.kind === 'diffusion' ? 'Diffusion' : 'Gerichtet'}`));
    $('particle-list').append(row);
  }
}
function selectParticle(identifier) {
  selectedParticleId = identifier; $('simulation-info').open = true; updateSimulationInfo(); drawScene();
}
function project(position) {
  if(hasFields(run)){
    const sx=Math.max(1e-12,world.maxX-world.minX),sy=Math.max(1e-12,world.maxY-world.minY),scale=Math.min((canvasWidth-70)/sx,(canvasHeight-70)/sy);
    return [canvasWidth/2+(position[0]-(world.minX+world.maxX)/2)*scale,canvasHeight/2-(position[1]-(world.minY+world.maxY)/2)*scale];
  }
  const dense = run.model.compartments.length > 6;
  const paddingX = dense ? Math.min(65, canvasWidth * .14) : Math.min(115, canvasWidth * .20), paddingY = dense ? 52 : 75;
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
  fieldView.draw(ctx,project);
  const frame = run.frames[frameIndex], points = run.model.compartments.map(c => project(c.position));
  const dense = points.length > 6 || hasFields(run);
  const distances = points.flatMap((p, i) => points.slice(i + 1).map(q => Math.hypot(p[0] - q[0], p[1] - q[1]))).filter(d => d > 0);
  const radius = dense ? Math.max(14, Math.min(32, Math.min(...distances) * .30)) : Math.max(26, Math.min(44, width / 13));
  nodeTargets = points.flatMap((point, i) => fieldView.inSlice(run.model.compartments[i].position)?[{point, radius:Math.max(radius + 8, 22), id:run.model.compartments[i].id}]:[]);
  run.model.routes.forEach((route, i) => {
    if(!fieldView.inSlice(run.model.compartments.find(c=>c.id===route.source).position)||!fieldView.inSlice(run.model.compartments.find(c=>c.id===route.target).position))return;
    const start = points[run.model.compartments.findIndex(c => c.id === route.source)], end = points[run.model.compartments.findIndex(c => c.id === route.target)];
    const dx = end[0] - start[0], dy = end[1] - start[1], length = Math.hypot(dx, dy);
    if (length < 1) return;
    const ux = dx / length, uy = dy / length;
    const a = [start[0] + ux * (radius + 8), start[1] + uy * (radius + 8)], b = [end[0] - ux * (radius + 10), end[1] - uy * (radius + 10)];
    const highlighted = selectedCompartmentId === route.source || selectedCompartmentId === route.target;
    ctx.strokeStyle = palette[i % palette.length] + (highlighted ? 'c0' : dense ? '25' : '50'); ctx.lineWidth = highlighted ? 1.8 : 1; ctx.setLineDash(route.kind === 'diffusion' ? [2, 5] : [5, 6]);
    ctx.beginPath(); ctx.moveTo(...a); ctx.lineTo(...b); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = palette[i % palette.length] + (dense && !highlighted ? '45' : 'a0');
    ctx.beginPath(); ctx.moveTo(...b); ctx.lineTo(b[0] - ux * 8 - uy * 3, b[1] - uy * 8 + ux * 3); ctx.lineTo(b[0] - ux * 8 + uy * 3, b[1] - uy * 8 - ux * 3); ctx.closePath(); ctx.fill();
    const product = run.model.transitions.flatMap(t => t.outputs ?? []).find(output => output.route === route.id);
    const place = product && run.model.places.find(p => p.id === product.place);
    ctx.font = '9px "Segoe UI", Arial'; ctx.textAlign = 'center'; ctx.fillStyle = '#86a6ac';
    if (!dense || (highlighted && route.source === selectedCompartmentId)) ctx.fillText(place ? translate(place.species) : route.id, (a[0] + b[0]) / 2 + uy * 17, (a[1] + b[1]) / 2 - ux * 17);
  });
  const next = run.frames[frameIndex + 1], byId = new Map((next?.particles ?? []).map(p => [p.id, p]));
  const alpha = playing && next && !reducedMotion.matches ? Math.min(1, (playhead - frame.tick) / (next.tick - frame.tick)) : 0;
  const inSlice=frame.particles.filter(p=>fieldView.inSlice(p.position));
  const visible = inSlice.slice(0, 2000);
  particleTargets = [];
  for (const particle of visible) {
    const following = byId.get(particle.id);
    const position = following && alpha > 0 ? particle.position.map((value, d) => value + (following.position[d] - value) * alpha) : particle.position;
    const [x, y] = project(position), color = speciesColor(run.model.places[particle.place].species, particle.route);
    particleTargets.push({id:particle.id, point:[x, y]});
    ctx.shadowColor = color; ctx.shadowBlur = visible.length > 300 ? 0 : 12; ctx.fillStyle = color; ctx.beginPath(); ctx.arc(x, y, dense ? 2 : 3.3, 0, Math.PI * 2); ctx.fill(); ctx.shadowBlur = 0;
    if (particle.id === selectedParticleId) { ctx.strokeStyle = '#fff'; ctx.lineWidth = 1.5; ctx.beginPath(); ctx.arc(x, y, 7, 0, 2 * Math.PI); ctx.stroke(); }
  }
  run.model.compartments.forEach((compartment, i) => {
    if(!fieldView.inSlice(compartment.position))return;
    const [x, y] = points[i], color = palette[i % palette.length], modules = frame.modules.filter(m => m.compartment === i);
    const status = moduleStatus(modules), active = ['open', 'active', 'responding'].includes(status);
    const selected = compartment.id === selectedCompartmentId;
    ctx.fillStyle = selected ? '#22534f' : '#17353c'; ctx.strokeStyle = selected ? '#fff' : color + (active ? 'c0' : '60'); ctx.lineWidth = selected ? 2 : 1;
    ctx.beginPath(); ctx.arc(x, y, radius + 8, 0, Math.PI * 2); ctx.stroke();
    ctx.beginPath(); ctx.arc(x, y, radius, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    ctx.fillStyle = color; ctx.textAlign = 'center'; ctx.font = `500 ${dense ? Math.min(18, radius * .7) : width < 500 ? 21 : 27}px "Segoe UI", Arial`; ctx.fillText(compartment.id, x, y + (dense ? 1 : 2));
    ctx.fillStyle = '#8aaeb0'; ctx.font = '8px "Segoe UI", Arial';
    if (!dense || radius >= 23) ctx.fillText(status ? translate(status) : 'Kompartiment', x, y + (dense ? 13 : 18));
    if (!dense) { ctx.fillStyle = '#b8cbcc'; ctx.font = '8px "Segoe UI", Arial'; ctx.fillText(`KOMPARTIMENT ${compartment.id}`, x, y < height / 2 ? y - radius - 15 : y + radius + 26); }
  });
  $('particle-note').textContent = inSlice.length > 2000 ? `${visible.length} von ${inSlice.length} Paketen dargestellt` : hasFields(run)?`${visible.length} Pakete im Schnitt · native Konzentrationsfelder`:'Punkte anklicken für Stoff, Herkunft und Ziel';
  $('show-simulation-info').textContent=hasFields(run)?'Simulation erklären':'Was sind die Punkte?';
}
function drawHistory() {
  if (!run) return;
  const [ctx, width, height] = fit(history); ctx.clearRect(0, 0, width, height);
  const left = 27, right = width - 8, top = 8, bottom = height - 24;
  const first = run.frames[0].tick, last = run.frames.at(-1).tick;
  const fields=hasFields(run);
  const exportHistory=fields&&fieldView.historyMode==='export';
  const values=series.map((summary,i)=>exportHistory?run.frames[i].field_state.membrane_net[fieldView.membrane].map(q=>q/run.manifest.field_layout.quanta_per_molecule):fields?summary.domains[fieldView.domain]:summary.totals.map(t=>t.free));
  const max = Math.max(fields?1e-12:2,values.reduce((limit, s) => s.reduce((a,b)=>Math.max(a,b),limit), 0)*(fields?1.05:1));
  const min=exportHistory?Math.min(0,...values.map(s=>Math.min(...s)))*1.05:0;
  const x = tick => left + (tick - first) / Math.max(1, last - first) * (right - left), y = value => bottom - (value-min) / (max-min) * (bottom - top);
  ctx.font = '8px "Segoe UI", Arial'; ctx.textAlign = 'right';
  for (let i = 0; i <= 2; i++) {
    const value = min+(max-min) * i / 2; ctx.strokeStyle = '#edf1f2'; ctx.lineWidth = 1; ctx.beginPath(); ctx.moveTo(left, y(value)); ctx.lineTo(right, y(value)); ctx.stroke();
    ctx.fillStyle = '#a0afb4'; ctx.fillText(fields?detailFormat(value):String(Math.round(value)), left - 10, y(value) + 3);
  }
  (fields?run.manifest.field_layout.fields.map(f=>run.model.species[f.species]):run.model.species).forEach((name, species) => {
    ctx.strokeStyle = speciesColor(name, species, plotPalette); ctx.lineWidth = 1.6; ctx.beginPath();
    run.frames.forEach((frame, i) => {
      const px = x(frame.tick), py = y(values[i][species]);
      if (i === 0 || (liveActive && frame.tick > run.frames[i - 1].tick + 1)) ctx.moveTo(px, py);
      else { ctx.lineTo(px, y(values[i-1][species])); ctx.lineTo(px, py); }
    }); ctx.stroke();
    if (liveActive) {
      ctx.fillStyle = speciesColor(name, species, plotPalette);
      run.frames.forEach((frame, i) => { ctx.beginPath(); ctx.arc(x(frame.tick), y(values[i][species]), 1.5, 0, 2 * Math.PI); ctx.fill(); });
    }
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
  if (liveActive) { sendLive(liveEvent.session.status === 'running' ? 'pause' : 'start'); return; }
  if (!run) return;
  if (playing) { pause(); render(); return; }
  if (frameIndex === run.frames.length - 1) select(0);
  playing = true; lastTime = performance.now(); $('play').setAttribute('aria-pressed', 'true');
  $('play-text').textContent = 'Pause'; $('play-icon').textContent = 'Ⅱ'; $('record-label').textContent = 'Wiedergabe läuft';
  $('play-icon').classList.add('pause');
});
$('restart').addEventListener('click', () => { if (liveActive) sendLive('reset'); else { pause(); select(0); } });
$('previous').addEventListener('click', () => { if (liveActive) sendLive('seek', {tick:liveEvent.state.tick - 1}); else { pause(); select(frameIndex - 1); } });
$('next').addEventListener('click', () => { if (liveActive) sendLive('step'); else { pause(); select(frameIndex + 1); } });
$('timeline').addEventListener('input', () => { if (liveActive) sendLive('seek', {tick:Number($('timeline').value)}); else { pause(); select(Number($('timeline').value)); } });
$('speed').addEventListener('change', () => { if (liveActive) sendLive('speed', {speed:Number($('speed').value)}); });
$('stop').addEventListener('click', () => sendLive('stop'));
$('example-model').addEventListener('change', () => selectExample($('example-model').value));
$('reload-example').addEventListener('click', () => selectExample($('example-model').value));
for (const id of ['close-compartment', 'done-compartment']) $(id).addEventListener('click', () => $('compartment-dialog').close());
scene.addEventListener('click', event => {
  const rect = scene.getBoundingClientRect(), x = event.clientX - rect.left, y = event.clientY - rect.top;
  const nearest = nodeTargets.map(target => ({...target, distance:Math.hypot(x - target.point[0], y - target.point[1])})).sort((a, b) => a.distance - b.distance)[0];
  if (nearest && nearest.distance <= nearest.radius) { openCompartment(nearest.id); return; }
  const particle = particleTargets.map(p => ({...p, distance:Math.hypot(x - p.point[0], y - p.point[1])})).sort((a, b) => a.distance - b.distance)[0];
  if (particle && particle.distance <= 12) { selectParticle(particle.id); $('particle-inspector').scrollIntoView({block:'nearest'}); }
});
$('simulation-info').addEventListener('toggle', updateSimulationInfo);
$('show-simulation-info').addEventListener('click', () => { $('simulation-info').open = true; updateSimulationInfo(); $('simulation-info').scrollIntoView({block:'nearest'}); });
for (const id of ['info-species', 'info-transport']) $(id).addEventListener('change', updateSimulationInfo);
$('clear-particle').addEventListener('click', () => { selectedParticleId = null; updateSimulationInfo(); drawScene(); });
$('compartment-dose-form').addEventListener('submit', async event => {
  event.preventDefault(); dialogError('');
  if (!await sendLive('status') || !editorCurrent()) return;
  const inputs = [];
  for (const {input, index, place} of editorContext.doses) {
    const target = Number(input.value);
    if (!input.value.trim() || !Number.isSafeInteger(target) || target < 0) { dialogError('Bitte nichtnegative ganze Molekülzahlen eingeben.'); return; }
    const delta = target - liveEvent.state.marking[index];
    if (delta) inputs.push({place, delta});
  }
  for(const entry of editorContext.fieldDoses){const target=Number(entry.input.value);if(!entry.input.value.trim()||!Number.isFinite(target)||target<0){dialogError('Bitte eine nichtnegative Konzentration eingeben.');return;}const actual=siteField(run,liveEvent.state,entry.compartment,entry.field);const delta=(target-actual.concentration)*actual.volume*run.manifest.field_layout.concentration_factor;if(Math.abs(delta)>=.0000005)inputs.push({domain:entry.domain,species:entry.species,position:entry.position,delta});}
  if (!inputs.length) { $('compartment-dose-result').textContent = 'Mengen unverändert.'; return; }
  const result = await sendLive('inputs', {inputs});
  if (!result) { dialogError($('error').textContent); return; }
  populateCompartment(); $('compartment-dose-result').textContent = `Mengen bei Tick ${liveEvent.state.tick} übernommen. Mit Fortsetzen weiter simulieren.`;
});
$('compartment-model-form').addEventListener('submit', async event => {
  event.preventDefault(); dialogError('');
  if (!await sendLive('status') || !editorCurrent()) return;
  try {
    const values = Object.fromEntries(editorContext.fields.filter(f => (f.input.tagName==='SELECT'?f.input.value:Number(f.input.value)) !== f.value || !f.input.value.trim()).map(f => [f.key, f.input.value]));
    if (!Object.keys(values).length) { dialogError('Keine Modellparameter geändert.'); return; }
    const model = applyCompartmentEdits(editorContext.model, selectedCompartmentId, values);
    const result = await sendLive('model', {model});
    if (!result) { dialogError($('error').textContent); return; }
    populateCompartment(); $('compartment-note').textContent = 'Modell übernommen. Lauf und Historie sind zurückgesetzt. Schließen und Start drücken.';
  } catch (failure) { dialogError(failure.message); }
});
$('dose-form').addEventListener('submit', event => {
  event.preventDefault(); const delta = Number($('dose-delta').value);
  if (!Number.isSafeInteger(delta) || delta === 0) { error('Bitte eine ganze Mengenänderung ungleich 0 eingeben.'); return; }
  sendLive('inputs', {inputs:[{place:$('dose-place').value, delta}]});
});
$('apply-model').addEventListener('click', () => sendLive('model', {model_text:$('model-json').value}));
$('save-model').addEventListener('click', () => download('simcell-model.json', run.model));
$('save-checkpoint').addEventListener('click', async () => { const result = await sendLive('checkpoint'); if (result) download('simcell-checkpoint.json', result.checkpoint); });
$('return-live').addEventListener('click', () => { liveActive = true; liveModelHash = ''; pause(); if (liveEvent) receiveLive(liveEvent, true); });
$('import-file').addEventListener('change', async event => {
  const file = event.target.files?.[0]; if (!file) return;
  try {
    if (file.size > 20000000) throw new Error('Datei größer als 20 MB. Bitte weniger Zustände exportieren.');
    const value = validateRun(JSON.parse(await file.text())); liveActive = false; loadRun(value);
    $('timeline').min = '0'; $('speed').disabled = false; $('playback-caption').textContent = 'Wiedergabe aufgezeichneter Zustände'; updateLiveControls();
    if(!hasFields(run))$('history-note').textContent = 'Freie Moleküle je Spezies · Die senkrechte Linie markiert den angezeigten Zustand.';
  }
  catch (failure) { error(`Import fehlgeschlagen: ${failure.message}`); }
  event.target.value = '';
});
new ResizeObserver(() => { if (run) { drawScene(); drawHistory(); } }).observe(document.querySelector('.scene-panel'));
window.addEventListener('resize', () => { if (run) { drawScene(); drawHistory(); } });
requestAnimationFrame(animate);
try {
  const native = await fetch('/api/state', {cache:'no-store'});
  if (native.status === 404) {
    const response = await fetch('./sample-run.json');
    if (!response.ok) throw new Error('Die Beispieldatei fehlt.');
    loadRun(await response.json());
  } else {
    const value = await native.json(); if (!native.ok) throw new Error(value.error ?? 'Gateway nicht erreichbar.');
    liveAvailable = liveActive = liveConnected = true; receiveLive(value, true); setInterval(pollLive, 200); await loadExamples();
  }
} catch (failure) { error(`Kein Lauf geladen: ${failure.message} Starte tools/run_demo.py oder importiere eine native Aufzeichnung.`); }
