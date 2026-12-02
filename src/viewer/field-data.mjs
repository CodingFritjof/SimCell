// Read-only decoding and projection of native finite-volume snapshots.
const demand = (yes, message) => {if (!yes) throw new Error(message);};
const count = n => Number.isSafeInteger(n) && n >= 0;
const vector = p => Array.isArray(p) && p.length === 3 && p.every(Number.isFinite);
const sum = values => values.reduce((total, value) => total + BigInt(value), 0n);
export const hasFields = run => run?.model?.schema === 'simcell.model.v2';
export const fieldUnit = run => run.model.units.concentration === 'uM' ? 'µM' : 'Moleküle/µm³';
export function fieldEntries(frame) {
  const s = frame.field_state;
  return s ? [...s.amounts, ...s.residuals, ...s.membrane_net].reduce((n, a) => n + a.length, 0) : 0;
}
export function validateFieldLayout(run) {
  const l = run.manifest.field_layout;
  demand(l && Array.isArray(l.shape) && l.shape.length === 3 && l.shape.every(n => count(n) && n >= 1 && n <= 128), 'Ungültiges Feldgitter.');
  const cells = l.shape.reduce((a,b) => a*b, 1);
  demand(cells <= 65536 && vector(l.min) && vector(l.max) && l.min.every((v,i) => v < l.max[i]), 'Ungültiger Feldraum.');
  demand(vector(l.spacing) && l.spacing.every((v,i)=>v>0&&Math.abs(v-(l.max[i]-l.min[i])/l.shape[i])<=Math.max(1,v)*1e-9) && count(l.substeps) && l.substeps>=1 && l.substeps<=4096, 'Ungültige Feldauflösung.');
  demand(Array.isArray(l.domains) && l.domains.length > 0 && l.domains.length <= 128 && Array.isArray(l.fields) && l.fields.length > 0 && l.fields.length <= 16, 'Ungültige Stoffräume.');
  demand(Array.isArray(l.node_volume_um3) && l.node_volume_um3.length > 0 && l.node_volume_um3.every(v => Number.isFinite(v) && v > 0), 'Ungültige Knoten-Volumina.');
  const nodes = l.node_volume_um3.length;demand(nodes<=cells,'Zu viele Feldknoten.');
  demand(nodes*l.fields.length <= 524288 && Array.isArray(l.voxel_node) && l.voxel_node.length === cells && l.voxel_node.every(n => count(n) && n < nodes), 'Ungültige Feldzuordnung.');
  demand(Array.isArray(l.voxel_domain) && l.voxel_domain.length === cells && l.voxel_domain.every(n => count(n) && n < l.domains.length), 'Ungültige Raumzuordnung.');
  demand(Array.isArray(l.node_domain) && l.node_domain.length === nodes && l.node_domain.every(n => count(n) && n < l.domains.length), 'Ungültige Knotenräume.');
  demand(l.quanta_per_molecule === 1000000 && [1,602.214076].includes(l.concentration_factor) && count(l.edge_count) && l.edge_count <= cells*3, 'Unbekanntes Feldprofil.');
  demand(['molecule/um3','uM'].includes(run.model.units?.concentration) && l.concentration_factor === (run.model.units.concentration === 'uM' ? 602.214076 : 1), 'Inkonsistente Konzentrationseinheit.');
  demand(Array.isArray(l.initial_species_quanta) && l.initial_species_quanta.length === run.model.species.length && l.initial_species_quanta.every(count), 'Ungültige Anfangsbilanz.');
  demand(Array.isArray(l.membranes) && l.membranes.length <= 128, 'Ungültige Membranen.');
  demand(new Set(l.domains.map(d=>d.id)).size===l.domains.length,'Doppelte Stoffraum-ID.');
  for (const [d,domain] of l.domains.entries()) {
    demand(typeof domain.id === 'string' && vector(domain.min) && vector(domain.max) && ['mixed','spatial'].includes(domain.mode) && Number.isFinite(domain.volume_um3) && domain.volume_um3 > 0, 'Ungültige Domain.');
    demand(Array.isArray(domain.nodes) && domain.nodes.length > 0 && domain.nodes.every(n => count(n) && n < nodes && l.node_domain[n] === d), 'Ungültige Domain-Knoten.');
    demand(domain.min.every((v,i)=>v>=l.min[i]&&v<domain.max[i]&&domain.max[i]<=l.max[i]) && (domain.parent===null||count(domain.parent)&&domain.parent<l.domains.length&&domain.parent!==d), 'Ungültige Raumgrenzen.');
    demand(domain.mode!=='mixed'||domain.nodes.length===1,'Gemischter Raum hat mehrere Knoten.');
    demand(Math.abs(domain.nodes.reduce((v,n) => v + l.node_volume_um3[n], 0) - domain.volume_um3) <= Math.max(1,domain.volume_um3)*1e-9, 'Inkonsistentes Domainvolumen.');
  }
  demand(new Set(l.domains.flatMap(d => d.nodes)).size === nodes && l.domains.reduce((n,d) => n+d.nodes.length,0) === nodes, 'Doppelte oder fehlende Domain-Knoten.');
  demand(l.voxel_node.every((n,v) => l.node_domain[n] === l.voxel_domain[v]), 'Widersprüchliche Feldzuordnung.');
  demand(new Set(l.fields.map(f=>f.species)).size===l.fields.length,'Doppelter Feldstoff.');
  for (const f of l.fields) demand(count(f.species) && f.species < run.model.species.length && Number.isFinite(f.display_max) && f.display_max > 0 && Number.isFinite(f.diffusion_um2_s)&&f.diffusion_um2_s>=0, 'Ungültiger Feldstoff.');
  for (const m of l.membranes) {
    demand(typeof m.id === 'string' && count(m.inside) && count(m.outside) && m.inside!==m.outside && m.inside < l.domains.length && m.outside < l.domains.length, 'Ungültige Membranreferenz.');
    demand(Array.isArray(m.permeability)&&m.permeability.length===l.fields.length&&m.permeability.every(v=>Number.isFinite(v)&&v>=0)&&vector(m.face_center)&&vector(m.face_normal)&&Math.abs(Math.hypot(...m.face_normal)-1)<1e-9,'Ungültige Membranparameter.');
  }
  for(const c of run.model.compartments){
    const domain=l.domains.findIndex(d=>d.id===c.domain);
    demand(domain>=0&&c.position.every((v,i)=>v>=l.min[i]&&v<l.max[i]),'Ungültiger Prozessort im Feld.');
    const xyz=c.position.map((v,i)=>Math.min(l.shape[i]-1,Math.floor((v-l.min[i])/l.spacing[i])));
    demand(l.voxel_domain[(xyz[2]*l.shape[1]+xyz[1])*l.shape[0]+xyz[0]]===domain,'Prozessort liegt im falschen Stoffraum.');
  }
  return l;
}
export function validateFieldFrame(run, frame) {
  const l = run.manifest.field_layout, s = frame.field_state;
  const matrix = (a, rows, columns, check) => Array.isArray(a) && a.length === rows && a.every(row => Array.isArray(row) && row.length === columns && row.every(check));
  demand(s && matrix(s.amounts,l.fields.length,l.node_volume_um3.length,count), 'Ungültige Feldmengen.');
  demand(matrix(s.residuals,l.fields.length,l.edge_count,n => Number.isFinite(n) && Math.abs(n) < 1), 'Ungültige Restflüsse.');
  demand(matrix(s.membrane_net,l.membranes.length,l.fields.length,Number.isSafeInteger), 'Ungültige Membranflüsse.');
  for (const name of ['external_in','external_out']) demand(Array.isArray(s[name]) && s[name].length === run.model.species.length && s[name].every(count), 'Ungültige externe Feldbilanz.');
  demand(Array.isArray(frame.sensors) && frame.sensors.length <= 10000, 'Ungültige Sensorliste.');
  for (const sensor of frame.sensors) demand(typeof sensor.id === 'string' && count(sensor.compartment) && sensor.compartment < run.model.compartments.length && count(sensor.field) && sensor.field < l.fields.length && Number.isFinite(sensor.value) && sensor.value>=0 && typeof sensor.passed === 'boolean' && count(sensor.domain)&&sensor.domain<l.domains.length && ['local','mean'].includes(sensor.sample)&&['transition','rule'].includes(sensor.kind)&&Number.isFinite(sensor.min)&&sensor.min>=0&&(sensor.max===null||Number.isFinite(sensor.max)&&sensor.max>sensor.min), 'Ungültiger Sensorwert.');
}
export function fieldTotals(run, frame) {
  const totals = run.model.species.map(() => 0n), l = run.manifest.field_layout;
  frame.field_state.amounts.forEach((values, f) => totals[l.fields[f].species] += sum(values));
  return totals;
}
export function summarizeFields(run, frame, legacyFree, transit, initial) {
  const l = run.manifest.field_layout, q = BigInt(l.quanta_per_molecule), fields = fieldTotals(run, frame), ledger = frame.ledger;
  let global = 0n;
  const totals = run.model.species.map((species, i) => {
    const actualQ = (BigInt(legacyFree[i])+BigInt(transit[i])+BigInt(ledger.reacting[i]))*q+fields[i];
    const expectedQ = (BigInt(initial[i])+BigInt(ledger.produced[i])+BigInt(ledger.external_in[i])-BigInt(ledger.consumed[i])-BigInt(ledger.external_out[i]))*q+
      BigInt(l.initial_species_quanta[i])+BigInt(frame.field_state.external_in[i])-BigInt(frame.field_state.external_out[i]);
    global += actualQ;
    demand(actualQ >= 0n && actualQ <= BigInt(Number.MAX_SAFE_INTEGER), 'Feldmenge überschreitet den Anzeigebereich.');
    return {species, free:Number(BigInt(legacyFree[i])*q+fields[i])/Number(q), transit:transit[i], reacting:ledger.reacting[i],
      actual:Number(actualQ)/Number(q), expected:Number(expectedQ)/Number(q), balanced:actualQ === expectedQ};
  });
  demand(global <= BigInt(Number.MAX_SAFE_INTEGER), 'Gesamtmenge überschreitet das Feldbudget.');
  return {totals, balanced:totals.every(t => t.balanced), transit:transit.reduce((a,b) => a+b, 0)};
}
export function domainConcentration(run, frame, domain, field) {
  const l = run.manifest.field_layout, d = l.domains[domain];
  return Number(sum(d.nodes.map(n => frame.field_state.amounts[field][n]))) / l.quanta_per_molecule / d.volume_um3 / l.concentration_factor;
}
export function siteField(run, frame, compartment, field) {
  const l = run.manifest.field_layout, c = run.model.compartments[compartment];
  const xyz = c.position.map((v,i) => Math.min(l.shape[i]-1,Math.max(0,Math.floor((v-l.min[i])/(l.max[i]-l.min[i])*l.shape[i]))));
  const voxel = (xyz[2]*l.shape[1]+xyz[1])*l.shape[0]+xyz[0], node = l.voxel_node[voxel];
  const amount = frame.field_state.amounts[field][node] / l.quanta_per_molecule;
  return {node, domain:l.voxel_domain[voxel], amount, volume:l.node_volume_um3[node], concentration:amount/l.node_volume_um3[node]/l.concentration_factor};
}
export function fieldSlice(run, frame, field, z) {
  const l = run.manifest.field_layout;
  demand(count(z) && z < l.shape[2] && count(field) && field < l.fields.length, 'Ungültiger Feldschnitt.');
  const values = [], offset = z*l.shape[0]*l.shape[1];
  for (let i=0;i<l.shape[0]*l.shape[1];i++) { const node=l.voxel_node[offset+i]; values.push(frame.field_state.amounts[field][node]/l.quanta_per_molecule/l.node_volume_um3[node]/l.concentration_factor); }
  return {values, width:l.shape[0], height:l.shape[1], z:l.min[2]+(z+.5)*(l.max[2]-l.min[2])/l.shape[2]};
}
