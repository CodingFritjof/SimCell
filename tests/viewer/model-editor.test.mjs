import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {compartmentFields, applyCompartmentEdits, modelSummary} from '../../src/viewer/model-editor.mjs';
const load = name => JSON.parse(readFileSync(new URL(`../../examples/${name}.json`, import.meta.url)));

test('editing one compartment preserves structure and every other compartment', () => {
  const model = load('medium'), before = structuredClone(model);
  const fields = compartmentFields(model, 'N01');
  const quantity = fields.find(f => f.group === 'initial'), timing = fields.find(f => f.group === 'reactions');
  const threshold = fields.find(f => f.group === 'guards'), route = fields.find(f => f.group === 'transport');
  const values = {[quantity.key]:123, [timing.key]:17, [threshold.key]:15, [route.key]:2.5};
  const result = applyCompartmentEdits(model, 'N01', values);
  assert.deepEqual(model, before);
  for (const [key, value] of Object.entries(values)) {
    assert.equal(key.split('/').reduce((v, k) => v[k], result), value);
    let target = before; const path = key.split('/'); for (const k of path.slice(0, -1)) target = target[k]; target[path.at(-1)] = value;
  }
  assert.deepEqual(result, before);
  assert.deepEqual(modelSummary(result), {...modelSummary(model), initial:modelSummary(model).initial - quantity.value + 123});
});

test('unsafe values and fields outside the selected compartment are rejected atomically', () => {
  const model = load('feedback'), original = structuredClone(model), key = compartmentFields(model, 'A').find(f => f.group === 'initial').key;
  for (const bad of ['', ' ', null, true, -1, 0.1, Infinity, NaN, 9007199254740992]) assert.throws(() => applyCompartmentEdits(model, 'A', {[key]:bad}));
  const other = compartmentFields(model, 'B').find(f => f.group === 'initial').key;
  assert.throws(() => applyCompartmentEdits(model, 'A', {[key]:2, [other]:5}));
  assert.throws(() => applyCompartmentEdits(model, 'A', {'__proto__/x':2}));
  assert.throws(() => compartmentFields(model, 'missing'));
  assert.deepEqual(model, original);
});

test('geometry and transport edits enforce finite positive parameters and space bounds', () => {
  const model = load('complex'), fields = compartmentFields(model, 'N03');
  const volume = fields.find(f => f.path.at(-1) === 'volume_um3');
  const x = fields.find(f => f.path.includes('position'));
  const diffusion = fields.find(f => f.path.at(-1) === 'diffusion_um2_s');
  assert.ok(diffusion);
  for (const value of [0, -2, Infinity]) assert.throws(() => applyCompartmentEdits(model, 'N03', {[volume.key]:value}));
  assert.throws(() => applyCompartmentEdits(model, 'N03', {[x.key]:x.max + 1}));
  assert.throws(() => applyCompartmentEdits(model, 'N03', {[diffusion.key]:0}));
  assert.equal(applyCompartmentEdits(model, 'N03', {[diffusion.key]:'2.25'}).routes[diffusion.path[1]].diffusion_um2_s, 2.25);
});

test('omitted native defaults can be edited without changing untouched values', () => {
  const model = load('feedback'); delete model.places[0].initial; delete model.transitions[0].period_ticks;
  const fields = compartmentFields(model, 'A');
  assert.equal(fields.find(f => f.key === 'places/0/initial').value, 0);
  assert.equal(fields.find(f => f.key === 'transitions/0/period_ticks').value, 1);
  const edited = applyCompartmentEdits(model, 'A', {'places/0/initial':3, 'transitions/0/period_ticks':5});
  assert.equal(edited.places[0].initial, 3); assert.equal(edited.transitions[0].period_ticks, 5);
  assert.equal(model.places[0].initial, undefined);
});

test('v2 edits expose physical domains, field amounts, thresholds and shared coefficients', () => {
  const model=load('shared'),before=structuredClone(model),fields=compartmentFields(model,'P1');
  const find=end=>fields.find(f=>f.key.endsWith(end));
  const mode=find('/mode'),initial=fields.find(f=>f.group==='initial'),diffusion=find('/diffusion_um2_s');
  const membrane=fields.find(f=>f.key.startsWith('membranes/')),guard=find('/concentrations/0/min');
  assert.deepEqual(mode.choices,['mixed','spatial']);assert.ok(guard);assert.ok(membrane);
  assert.equal(fields.some(f=>f.key.endsWith('/volume_um3')),false);
  const values={[mode.key]:'spatial',[initial.key]:'123.125',[diffusion.key]:0,[membrane.key]:.01,[guard.key]:1.4};
  const result=applyCompartmentEdits(model,'P1',values);
  for(const [key,value]of Object.entries(values))assert.equal(key.split('/').reduce((v,k)=>v[k],result),key===mode.key?value:Number(value));
  assert.deepEqual(model,before);
  for(const bad of ['random',1,null,true])assert.throws(()=>applyCompartmentEdits(model,'P1',{[mode.key]:bad}));
  assert.throws(()=>applyCompartmentEdits(model,'P1',{[diffusion.key]:-1}));
  const outside=compartmentFields(model,'O').find(f=>f.group==='initial');
  assert.throws(()=>applyCompartmentEdits(model,'P1',{[outside.key]:10}));
});

test('root room bounds update global space and grid resolution stays integral', () => {
  const model=load('spatial'),fields=compartmentFields(model,'O');
  const min=fields.find(f=>f.path[0]==='domains'&&f.path[2]==='min'&&f.path[3]===0);
  const grid=fields.find(f=>f.key==='field_grid/shape/0');
  const edited=applyCompartmentEdits(model,'O',{[min.key]:-16,[grid.key]:32});
  assert.equal(edited.space.min[0],-16);assert.equal(edited.domains[min.path[1]].min[0],-16);
  assert.equal(edited.field_grid.shape[0],32);assert.equal(model.space.min[0],-12);
  for(const bad of [0,1.5,129])assert.throws(()=>applyCompartmentEdits(model,'O',{[grid.key]:bad}));
});
