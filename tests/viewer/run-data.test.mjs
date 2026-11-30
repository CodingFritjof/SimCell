import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { validateRun, summarizeFrame, playbackIndex } from '../../src/viewer/run-data.mjs';

const sample = JSON.parse(readFileSync(new URL('../../src/viewer/sample-run.json', import.meta.url)));
test('the bundled recording is a valid native export with balanced pools', () => {
  assert.equal(validateRun(sample), sample);
  for (const frame of sample.frames) assert.equal(summarizeFrame(sample, frame).balanced, true);
  assert.equal(sample.manifest.engine.version, 'simcell-native-0.1.0');
  assert.equal(sample.frames.at(-1).tick, 240);
});
test('lookup handles irregular exported boundaries without inventing a state', () => {
  const frames = [{ tick:3 }, { tick:8 }, { tick:17 }];
  assert.equal(playbackIndex(frames, 0), 0);
  assert.equal(playbackIndex(frames, 7.9), 0);
  assert.equal(playbackIndex(frames, 8), 1);
  assert.equal(playbackIndex(frames, 100), 2);
});
test('observer derivation cannot mutate native snapshots', () => {
  const before = JSON.stringify(sample);
  for (const frame of sample.frames) summarizeFrame(sample, frame);
  validateRun(sample);
  assert.equal(JSON.stringify(sample), before);
});
test('broken schemas, indices and time order are rejected before display', () => {
  const mutations = [
    value => value.format = 'unknown',
    value => value.manifest.tick_seconds = 0,
    value => value.frames[1].tick = value.frames[0].tick,
    value => value.frames[0].marking[0] = -1,
    value => value.frames[0].modules[0].symbol = 999,
    value => value.frames[1].particles[0].route = 999,
    value => value.frames[1].particles[0].position = [NaN, 0, 0],
    value => value.frames[1].particles.push(value.frames[1].particles[0]),
    value => value.manifest.transition_ids[0] = 'missing',
    value => value.frames = [],
  ];
  for (const mutate of mutations) { const value = structuredClone(sample); mutate(value); assert.throws(() => validateRun(value)); }
});
test('a ledger mismatch remains visible as a mismatch', () => {
  const value = structuredClone(sample); value.frames[0].marking[0] = 1;
  validateRun(value);
  assert.equal(summarizeFrame(value, value.frames[0]).balanced, false);
});
