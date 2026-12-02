// Read-only annotations of native snapshots. No simulation or concentration solver.
import {summarizeFrame} from './run-data.mjs';

export function simulationFacts(run, frame, summary = summarizeFrame(run, frame)) {
  return {totals:summary.totals, packets:frame.particles.length, molecules:summary.transit,
    directed:frame.particles.filter(p => run.model.routes[p.route].kind === 'directed').length,
    diffusing:frame.particles.filter(p => run.model.routes[p.route].kind === 'diffusion').length,
    pendingReactions:frame.events?.length ?? 0, modules:frame.modules.length,
    firings:frame.firing_counts.reduce((sum, value) => sum + BigInt(value), 0n)};
}

export function particleList(run, frame, {species = '', kind = '', limit = 25} = {}) {
  if (!Number.isSafeInteger(limit) || limit < 1 || limit > 100) throw new Error('Invalid display limit');
  const items = []; let matching = 0;
  for (const particle of frame.particles) {
    if (species && run.model.places[particle.place].species !== species) continue;
    if (kind && run.model.routes[particle.route].kind !== kind) continue;
    ++matching; if (items.length < limit) items.push(particle);
  }
  return {matching, items};
}

export function inspectParticle(run, frame, identifier) {
  const particle = frame.particles.find(p => p.id === identifier);
  if (!particle) return null;
  const route = run.model.routes[particle.route], place = run.model.places[particle.place];
  const target = run.model.compartments.find(c => c.id === route.target);
  const ageTicks = Number.isSafeInteger(particle.departed) && particle.departed <= frame.tick ? frame.tick - particle.departed : null;
  return {id:particle.id, kind:route.kind, amount:particle.amount, species:place.species,
    route:route.id, source:route.source, target:route.target, pool:place.id, position:[...particle.position],
    ageSeconds:ageTicks === null ? null : ageTicks * run.manifest.tick_seconds,
    distance:Math.hypot(...particle.position.map((p, i) => p - target.position[i])),
    arrivalSeconds:route.kind === 'directed' && Number.isSafeInteger(particle.arrival) ? particle.arrival * run.manifest.tick_seconds : null,
    diffusion:route.diffusion_um2_s ?? null, captureRadius:route.capture_radius_um ?? null};
}
