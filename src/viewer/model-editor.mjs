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
    for (const kind of ['field_inputs','field_outputs']) (transition[kind]??[]).forEach((arc,j)=>
      add(['transitions',i,kind,j,'weight'],`${transition.id} · ${arc.species} ${kind==='field_inputs'?'Verbrauch':'Ausgabe'} (Moleküle)`,'reactions',{min:1,integer:true,max:Math.floor(MAX/1000000)}));
    (transition.concentrations??[]).forEach((guard,j)=>{for(const kind of ['min','max'])if(guard[kind]!==undefined)add(['transitions',i,'concentrations',j,kind],`${transition.id} · ${guard.species} ${kind==='min'?'ab':'unter'} (${model.units.concentration})`,'guards',{min:0});});
  });
  (model.rules ?? []).forEach((rule, i) => {
    if (rule.compartment !== compartmentId) return;
    for (const kind of ['reads', 'inhibitors']) (rule[kind] ?? []).forEach((arc, j) =>
      add(['rules', i, kind, j, 'weight'], `${rule.id} · ${arc.place} ${kind === 'reads' ? 'mindestens' : 'unter'}`, 'guards', {min:1, integer:true, max:MAX}));
    (rule.concentrations??[]).forEach((guard,j)=>{for(const kind of ['min','max'])if(guard[kind]!==undefined)add(['rules',i,'concentrations',j,kind],`${rule.id} · ${guard.species} ${kind==='min'?'ab':'unter'} (${model.units.concentration})`,'guards',{min:0});});
  });
  for (let d = 0; d < 3; d++) add(['compartments', index, 'position', d], `Position ${['x', 'y', 'z'][d]} (µm)`, 'space', {min:model.space.min[d], max:model.space.max[d]});
  if(model.schema==='simcell.model.v2'){
    const domain=model.domains.findIndex(d=>d.id===model.compartments[index].domain),d=model.domains[domain];
    add(['domains',domain,'mode'],`${d.id} · Mischung`,'space',{choices:['mixed','spatial'],choiceLabels:['Gut durchmischt','Räumlich']});
    for(const kind of ['min','max'])for(let axis=0;axis<3;axis++)add(['domains',domain,kind,axis],`${d.id} · ${kind==='min'?'untere':'obere'} Grenze ${['x','y','z'][axis]} (µm)`,'space',{min:d.parent===undefined?-1e9:model.space.min[axis],max:d.parent===undefined?1e9:model.space.max[axis]});
    for(let axis=0;axis<3;axis++)add(['field_grid','shape',axis],`Gitterauflösung ${['x','y','z'][axis]} (global)`,'space',{min:1,max:128,integer:true});
    (d.initial??[]).forEach((entry,j)=>{const key=entry.amount!==undefined?'amount':'concentration';add(['domains',domain,'initial',j,key],`${d.id} · ${entry.species} (${key==='amount'?'Moleküle':model.units.concentration})`,'initial',{min:0});});
    model.fields.forEach((f,i)=>add(['fields',i,'diffusion_um2_s'],`${f.species} · Diffusion D (µm²/s, global)`,'transport',{min:0}));
    model.membranes.forEach((m,i)=>{if(m.inside!==d.id&&m.outside!==d.id)return;(m.permeability??[]).forEach((p,j)=>add(['membranes',i,'permeability',j,'um_s'],`${m.id} · ${p.species} Durchlässigkeit (µm/s)`,'transport',{min:0}));});
  }else add(['compartments', index, 'volume_um3'], 'Volumen (µm³, Metadatum)', 'space', {positive:true});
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
    if(field.choices){if(!field.choices.includes(raw))throw new Error(`${field.label}: Ungültige Auswahl.`);let target=result;for(const part of field.path.slice(0,-1))target=target[part];target[field.path.at(-1)]=raw;continue;}
    const value = Number(raw);
    if (!Number.isFinite(value) || (field.integer && !Number.isSafeInteger(value)) ||
        (field.min !== undefined && value < field.min) || (field.max !== undefined && value > field.max) || (field.positive && value <= 0))
      throw new Error(`${field.label}: Ungültiger Zahlenwert.`);
    let target = result; for (const part of field.path.slice(0, -1)) target = target[part];
    target[field.path.at(-1)] = value;
    if(model.schema==='simcell.model.v2'&&field.path[0]==='domains'&&model.domains[field.path[1]].parent===undefined&&['min','max'].includes(field.path[2]))result.space[field.path[2]][field.path[3]]=value;
  }
  return result;
}

export function modelSummary(model) {
  return {compartments:model.compartments.length, places:model.places.length, transitions:model.transitions.length,
    routes:model.routes.length, initial:model.places.reduce((sum, p) => sum + (p.initial ?? 0), 0)};
}
