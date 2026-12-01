import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {simulationFacts, particleList, inspectParticle} from '../../src/viewer/simulation-info.mjs';
import {validateRun} from '../../src/viewer/run-data.mjs';
const sample = JSON.parse(readFileSync(new URL('../../src/viewer/sample-run.json', import.meta.url)));

test('one directed marker can represent multiple molecules without changing native state', () => {
  const run = structuredClone(sample), frame = run.frames[1];
  frame.particles[0].amount = 7;
  const before = JSON.stringify(run), facts = simulationFacts(run, frame);
  assert.equal(facts.packets, 1); assert.equal(facts.directed, 1); assert.equal(facts.diffusing, 0); assert.equal(facts.molecules, 7);
  const p = inspectParticle(run, frame, 1);
  assert.equal(p.amount, 7); assert.equal(p.source, 'A'); assert.equal(p.target, 'B'); assert.equal(p.pool, 'B.signal');
  assert.equal(p.ageSeconds, 0); assert.equal(p.arrivalSeconds, 2);
  assert.equal(JSON.stringify(run), before);
});

test('diffusion details include three-dimensional distance and no fixed arrival time', () => {
  const run = structuredClone(sample), frame = run.frames[1];
  run.model.routes[0] = {...run.model.routes[0], kind:'diffusion', diffusion_um2_s:2, capture_radius_um:1};
  frame.particles[0].position = [7, -4, 5];
  const detail = inspectParticle(run, frame, 1);
  assert.equal(detail.distance, 5); assert.equal(detail.arrivalSeconds, null); assert.equal(detail.diffusion, 2);
  assert.equal(simulationFacts(run, frame).diffusing, 1);
  assert.equal(inspectParticle(run, run.frames[0], 1), null);
  detail.position[2] = 100; assert.equal(frame.particles[0].position[2], 5);
});

test('bounded packet filtering counts every matching entry and keeps species and route types distinct', () => {
  const run = structuredClone(sample), frame = run.frames[1];
  const a = frame.particles[0]; run.model.routes.push({...run.model.routes[0], id:'brownian', kind:'diffusion'});
  frame.particles = Array.from({length:80}, (_, i) => ({...a, id:i+1, route:i % 2 ? 3 : 0}));
  const matches = particleList(run, frame, {species:'signal', kind:'diffusion'});
  assert.equal(matches.matching, 40); assert.equal(matches.items.length, 25);
  assert.ok(matches.items.every(p => p.route === 3));
  assert.equal(particleList(run, frame, {species:'inhibitor'}).matching, 0);
  assert.throws(() => particleList(run, frame, {limit:0}));
  assert.equal(particleList(run, run.frames[0]).matching, 0);
});

test('incomplete imported diffusion parameters are rejected before inspection', () => {
  for (const route of [{kind:'unknown'}, {kind:'diffusion', diffusion_um2_s:1}, {kind:'directed', speed_um_s:0}]) {
    const run = structuredClone(sample); run.model.routes[0] = {...run.model.routes[0], ...route};
    assert.throws(() => validateRun(run));
  }
});
