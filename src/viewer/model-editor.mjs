// Model definition editing only. Runtime quantities and validation remain native.
const MAX = Number.MAX_SAFE_INTEGER;

export function compartmentFields(model, compartmentId) {
  const index = model.compartments.findIndex(c => c.id === compartmentId);
  if (index < 0) throw new Error('Das Kompartiment existiert nicht mehr.');
  const fields = [];
  const add = (path, label, group, options = {}) => {
    let value = model; for (const key of path) value = value[key];
    fields.push({key:path.join('/'), path, label, group, value:value ?? options.defaultValue, ...options});
  };
  model.places.forEach((place, i) => {
    if (place.compartment === compartmentId) add(['places', i, 'initial'], place.id, 'initial', {min:0, integer:true, max:MAX, defaultValue:0});
  });
  model.transitions.forEach((transition, i) => {
    if (transition.compartment !== compartmentId) return;
    add(['transitions', i, 'delay_ticks'], `${transition.id} · Verzögerung (Ticks)`, 'reactions', {min:1, integer:true, max:MAX});
    add(['transitions', i, 'period_ticks'], `${transition.id} · Feuerabstand (Ticks)`, 'reactions', {min:1, integer:true, max:MAX, defaultValue:1});
    for (const kind of ['reads', 'inhibitors']) (transition[kind] ?? []).forEach((arc, j) =>
      add(['transitions', i, kind, j, 'weight'], `${transition.id} · ${arc.place} ${kind === 'reads' ? 'mindestens' : 'unter'}`, 'guards', {min:1, integer:true, max:MAX}));
  });
  (model.rules ?? []).forEach((rule, i) => {
    if (rule.compartment !== compartmentId) return;
    for (const kind of ['reads', 'inhibitors']) (rule[kind] ?? []).forEach((arc, j) =>
      add(['rules', i, kind, j, 'weight'], `${rule.id} · ${arc.place} ${kind === 'reads' ? 'mindestens' : 'unter'}`, 'guards', {min:1, integer:true, max:MAX}));
  });
  for (let d = 0; d < 3; d++) add(['compartments', index, 'position', d], `Position ${['x', 'y', 'z'][d]} (µm)`, 'space', {min:model.space.min[d], max:model.space.max[d]});
  add(['compartments', index, 'volume_um3'], 'Volumen (µm³, Metadatum)', 'space', {positive:true});
  (model.routes ?? []).forEach((route, i) => {
    if (route.source !== compartmentId) return;
    if (route.kind === 'directed') add(['routes', i, 'speed_um_s'], `${route.id} · Geschwindigkeit (µm/s)`, 'transport', {positive:true});
    else {
      add(['routes', i, 'diffusion_um2_s'], `${route.id} · Diffusion D (µm²/s)`, 'transport', {positive:true});
      add(['routes', i, 'capture_radius_um'], `${route.id} · Zielradius (µm)`, 'transport', {positive:true});
    }
  });
  return fields;
}

export function applyCompartmentEdits(model, compartmentId, values) {
  const fields = new Map(compartmentFields(model, compartmentId).map(f => [f.key, f]));
  const result = structuredClone(model);
  for (const [key, raw] of Object.entries(values)) {
    const field = fields.get(key);
    if (!field) throw new Error('Unbekanntes Parameterfeld.');
    if (raw === null || typeof raw === 'boolean' || (typeof raw === 'string' && !raw.trim())) throw new Error(`${field.label}: Wert fehlt.`);
    const value = Number(raw);
    if (!Number.isFinite(value) || (field.integer && !Number.isSafeInteger(value)) ||
        (field.min !== undefined && value < field.min) || (field.max !== undefined && value > field.max) || (field.positive && value <= 0))
      throw new Error(`${field.label}: Ungültiger Zahlenwert.`);
    let target = result; for (const part of field.path.slice(0, -1)) target = target[part];
    target[field.path.at(-1)] = value;
  }
  return result;
}

export function modelSummary(model) {
  return {compartments:model.compartments.length, places:model.places.length, transitions:model.transitions.length,
    routes:model.routes.length, initial:model.places.reduce((sum, p) => sum + (p.initial ?? 0), 0)};
}
