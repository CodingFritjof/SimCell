import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {validateRun, summarizeFrame} from '../../src/viewer/run-data.mjs';
import {domainConcentration, fieldSlice, siteField, fieldUnit} from '../../src/viewer/field-data.mjs';
const hand = JSON.parse(readFileSync(new URL('../reference/field-transport-hand.json',import.meta.url)));

test('complete hand-calculated membrane states decode with exact quantum balances', () => {
  const before=JSON.stringify(hand);assert.equal(validateRun(hand),hand);
  const state=hand.frames[1],summary=summarizeFrame(hand,state);
  assert.equal(summary.balanced,true);assert.equal(summary.totals[0].actual,1);
  assert.equal(domainConcentration(hand,state,0,0),.75);
  assert.equal(domainConcentration(hand,state,1,0),.25);
  assert.deepEqual(siteField(hand,state,0,0),{node:0,domain:0,amount:.75,volume:1,concentration:.75});
  assert.deepEqual(fieldSlice(hand,state,0,0).values,[.75,.25]);
  assert.equal(JSON.stringify(hand),before);
});

test('mixed domains render uniformly across their native voxels and slices are bounded', () => {
  const run=structuredClone(hand),l=run.manifest.field_layout;l.shape=[4,1,1];l.spacing[0]=.5;l.voxel_node=[0,0,1,1];l.voxel_domain=[0,0,1,1];
  validateRun(run);assert.deepEqual(fieldSlice(run,run.frames[1],0,0).values,[.75,.75,.25,.25]);
  assert.throws(()=>fieldSlice(run,run.frames[1],0,1));
  assert.throws(()=>fieldSlice(run,run.frames[1],2,0));
});

test('units change display normalization without moving molecules', () => {
  const run=structuredClone(hand);run.model.units.concentration='uM';run.manifest.field_layout.concentration_factor=602.214076;
  validateRun(run);assert.equal(fieldUnit(run),'µM');
  assert.equal(domainConcentration(run,run.frames[1],0,0),.75/602.214076);
  assert.equal(summarizeFrame(run,run.frames[1]).totals[0].actual,1);
});

test('malformed field state and geometry are rejected while a one-quantum imbalance remains visible', () => {
  for(const mutate of [r=>r.frames[1].field_state.amounts[0][0]=-.1,r=>r.frames[1].field_state.residuals[0][0]=1,
    r=>r.manifest.field_layout.voxel_node[0]=99,r=>r.manifest.field_layout.node_volume_um3[0]=0,
    r=>r.frames[1].field_state.amounts[0][0]=.5,r=>r.manifest.field_layout.quanta_per_molecule=1,
    r=>r.manifest.field_layout.domains[0].nodes.push(1),r=>r.manifest.field_layout.concentration_factor=602.214076,
    r=>delete r.manifest.field_layout.spacing,r=>r.manifest.field_layout.membranes[0].permeability=null,
    r=>r.manifest.field_layout.membranes[0].face_normal=null,r=>r.model.compartments[0].domain='missing',
    r=>r.frames[0].sensors.push({id:'broken',compartment:0,field:0,value:1,passed:true})]) {
    const r=structuredClone(hand);mutate(r);assert.throws(()=>validateRun(r));
  }
  const r=structuredClone(hand);r.frames[1].field_state.amounts[0][0]++;
  validateRun(r);assert.equal(summarizeFrame(r,r.frames[1]).balanced,false);
});
