// Observer data contract only. No transition firing, rewriting, RNG or transport solver.
import {hasFields, validateFieldLayout, validateFieldFrame, summarizeFields, fieldEntries} from './field-data.mjs';
const demand = (condition, message) => { if (!condition) throw new Error(message); };
const count = value => Number.isSafeInteger(value) && value >= 0;
const vector = value => Array.isArray(value) && value.length === 3 && value.every(Number.isFinite);
const array = (value, name, max) => demand(Array.isArray(value) && value.length <= max, `${name}: ungültige Größe.`);
const index = (value, size) => count(value) && value < size;
const uniqueIds = entries => new Set(entries.map(item => item.id)).size === entries.length;

export function validateRun(run) {
  demand(run?.format === 'simcell.run.v1', 'Keine SimCell-Aufzeichnung im Format v1.');
  const model = run.model, manifest = run.manifest;
  demand(['simcell.model.v1', 'simcell.model.v2'].includes(model?.schema) && typeof model.name === 'string', 'Das Modell fehlt.');
  demand(manifest && typeof manifest.engine?.version === 'string' && typeof manifest.model_hash === 'string', 'Das Laufmanifest fehlt.');
  demand(Number.isFinite(manifest.tick_seconds) && manifest.tick_seconds > 0, 'Ungültige Tickdauer.');
  demand(['discrete-ticks-v1', 'brownian-pcg32-v1', 'conservative-fields-quanta-v1'].includes(manifest.profile), 'Unbekanntes Ausführungsprofil.');
  demand(hasFields(run) === (manifest.profile === 'conservative-fields-quanta-v1'), 'Modell und Feldprofil passen nicht zusammen.');
  for (const [name, max] of [['compartments', 16], ['places', 256], ['species', 16], ['symbols', 128], ['routes', 128], ['transitions', 512]]) array(model[name], name, max);
  demand(model.compartments.length > 0 && (hasFields(run) || model.places.length > 0) && model.species.length > 0, 'Leeres Modell.');
  for (const entries of [model.compartments, model.places, model.routes, model.transitions]) {
    demand(uniqueIds(entries) && entries.every(item => typeof item.id === 'string' && item.id.length <= 120), 'Ungültige oder doppelte IDs.');
  }
  for (const entries of [model.species, model.symbols]) demand(new Set(entries).size === entries.length && entries.every(x => typeof x === 'string'), 'Ungültige Typ-IDs.');
  const compartmentIds = new Set(model.compartments.map(item => item.id));
  for (const compartment of model.compartments) demand(vector(compartment.position), 'Ungültige Kompartimentposition.');
  for (const place of model.places) demand(compartmentIds.has(place.compartment) && model.species.includes(place.species) && count(place.initial ?? 0), 'Ungültiger Mengenpool.');
  for (const route of model.routes) {
    demand(compartmentIds.has(route.source) && compartmentIds.has(route.target), 'Ungültiger Transportweg.');
    demand(route.kind === 'directed' ? Number.isFinite(route.speed_um_s) && route.speed_um_s > 0 :
      route.kind === 'diffusion' && Number.isFinite(route.diffusion_um2_s) && route.diffusion_um2_s > 0 && Number.isFinite(route.capture_radius_um) && route.capture_radius_um > 0, 'Ungültige Transportparameter.');
  }
  demand(Array.isArray(manifest.transition_ids) && manifest.transition_ids.length === model.transitions.length && new Set(manifest.transition_ids).size === model.transitions.length && manifest.transition_ids.every(id => model.transitions.some(t => t.id === id)), 'Ungültige Übergangszuordnung.');
  array(run.frames, 'Zustandsbilder', 5000);
  demand(run.frames.length > 0, 'Die Aufzeichnung enthält keine Zustände.');
  if (hasFields(run)) validateFieldLayout(run);
  let previousTick = -1, totalParticles = 0, totalModules = 0, totalFields = 0;
  for (const frame of run.frames) {
    demand(count(frame.tick) && frame.tick > previousTick, 'Zeitgrenzen sind nicht streng aufsteigend.');
    previousTick = frame.tick;
    demand(Array.isArray(frame.marking) && frame.marking.length === model.places.length && frame.marking.every(count), 'Ungültige Markierung.');
    for (const key of ['reacting', 'produced', 'consumed', 'external_in', 'external_out']) demand(Array.isArray(frame.ledger?.[key]) && frame.ledger[key].length === model.species.length && frame.ledger[key].every(count), 'Ungültige Stoffbilanz.');
    demand(Array.isArray(frame.firing_counts) && frame.firing_counts.length === model.transitions.length && frame.firing_counts.every(count), 'Ungültige Feuerzählung.');
    array(frame.particles, 'Teilchen', 100000);
    array(frame.modules, 'L-Module', 100000);
    totalParticles += frame.particles.length; totalModules += frame.modules.length;
    demand(totalParticles <= 500000 && totalModules <= 500000, 'Zu viele Entitäten für diese kleine Anzeige. Bitte seltener abtasten.');
    demand(uniqueIds(frame.particles) && uniqueIds(frame.modules), 'Doppelte Entitäts-ID.');
    for (const p of frame.particles) demand(count(p.id) && p.id > 0 && count(p.amount) && p.amount > 0 && index(p.route, model.routes.length) && index(p.place, model.places.length) && vector(p.position), 'Ungültiges Teilchen.');
    for (const m of frame.modules) demand(count(m.id) && m.id > 0 && index(m.compartment, model.compartments.length) && index(m.symbol, model.symbols.length) && Number.isSafeInteger(m.value) && count(m.age), 'Ungültiges L-Modul.');
    if (hasFields(run)) { validateFieldFrame(run, frame); totalFields += fieldEntries(frame); demand(totalFields <= 2000000, 'Zu viele Feldwerte. Bitte seltener abtasten.'); }
    summarizeFrame(run, frame); // Also verifies representable aggregate counts.
  }
  return run;
}

export function summarizeFrame(run, frame) {
  const { model } = run;
  const free = model.species.map(() => 0), transit = [...free], initial = [...free];
  for (let i = 0; i < model.places.length; i++) {
    const place = model.places[i], species = model.species.indexOf(place.species);
    free[species] += frame.marking[i]; initial[species] += place.initial ?? 0;
  }
  for (const p of frame.particles) transit[model.species.indexOf(model.places[p.place].species)] += p.amount;
  if (hasFields(run)) return summarizeFields(run, frame, free, transit, initial);
  const totals = model.species.map((species, i) => {
    const actual = free[i] + frame.ledger.reacting[i] + transit[i];
    const expected = initial[i] + frame.ledger.produced[i] + frame.ledger.external_in[i] - frame.ledger.consumed[i] - frame.ledger.external_out[i];
    demand(count(actual) && Number.isSafeInteger(expected), 'Mengen überschreiten den Anzeigebereich.');
    return { species, free: free[i], transit: transit[i], reacting: frame.ledger.reacting[i], actual, expected, balanced: actual === expected };
  });
  return { totals, balanced: totals.every(item => item.balanced), transit: transit.reduce((a, b) => a + b, 0) };
}

export function playbackIndex(frames, seconds) {
  let low = 0, high = frames.length - 1;
  while (low < high) {
    const middle = Math.ceil((low + high) / 2);
    if (frames[middle].tick <= seconds) low = middle; else high = middle - 1;
  }
  return low;
}
