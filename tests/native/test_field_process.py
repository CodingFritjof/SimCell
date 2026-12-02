"""Real-process acceptance for T13-T16: field references, conservation and live replay."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ENGINE=Path(sys.argv.pop(1)).resolve()
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from live_gateway import NativeBridge


class FieldProcesses(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.work=Path(self.temp.name)

    def execute(self, model, name, ticks=240, extra=()):
        path=ROOT/'examples'/f'{model}.json' if isinstance(model,str) else self.work/f'{name}-model.json'
        if not isinstance(model,str):path.write_text(json.dumps(model),encoding='utf-8')
        output=self.work/f'{name}-run.json';checkpoint=self.work/f'{name}-checkpoint.json'
        command=[str(ENGINE),'--model',str(path),'--ticks',str(ticks),'--sample-every','20','--output',str(output),'--checkpoint',str(checkpoint),*map(str,extra)]
        p=subprocess.run(command,capture_output=True,text=True,timeout=30)
        self.assertEqual(p.returncode,0,p.stderr)
        return json.loads(p.stdout),json.loads(output.read_text()),json.loads(checkpoint.read_text())

    def command(self,bridge,op,**args):
        r=bridge.request({'op':op,**args});self.assertTrue(r['ok'],r.get('error'));return r

    def test_definitions_and_full_hand_reference(self):
        p=subprocess.run([sys.executable,str(ROOT/'tools/generate_field_examples.py'),'--check'],capture_output=True,text=True,timeout=10)
        self.assertEqual(p.returncode,0,p.stdout+p.stderr)
        hand=json.loads((ROOT/'tests/reference/field-transport-hand.json').read_text())
        _,run,_=self.execute(hand['model'],'hand',ticks=1)
        self.assertEqual(run['frames'],hand['frames'])
        self.assertEqual(run['manifest']['field_layout'],hand['manifest']['field_layout'])

    def test_repeat_reference_sampling_and_every_species_balance(self):
        for model in ['shared','spatial','secretory']:
            with self.subTest(model=model):
                values=[self.execute(model,f'{model}-{i}',extra=extra) for i,extra in enumerate([[],[],['--mode','reference'],['--sample-every','20']][:3])]
                self.assertEqual(values[0][1]['frames'],values[1][1]['frames'])
                self.assertEqual(values[0][1]['frames'],values[2][1]['frames'])
                self.assertEqual(len({v[0]['metrics']['final_state_hash'] for v in values}),1)
                _,run,cp=values[0];layout=run['manifest']['field_layout'];unit=layout['quanta_per_molecule']
                for state in run['frames']:
                    for i,species in enumerate(run['model']['species']):
                        field=sum(sum(state['field_state']['amounts'][f]) for f,v in enumerate(layout['fields']) if v['species']==i)
                        free=sum(n for n,place in zip(state['marking'],run['model']['places']) if place['species']==species)
                        transit=sum(p['amount'] for p in state['particles'] if run['model']['places'][p['place']]['species']==species)
                        ledger=state['ledger'];actual=(free+transit+ledger['reacting'][i])*unit+field
                        expected=(sum(p.get('initial',0) for p in run['model']['places'] if p['species']==species)+ledger['produced'][i]-ledger['consumed'][i]+ledger['external_in'][i]-ledger['external_out'][i])*unit+layout['initial_species_quanta'][i]+state['field_state']['external_in'][i]-state['field_state']['external_out'][i]
                        self.assertEqual(actual,expected)
                self.assertGreater(sum(cp['state']['firing_counts']),0)

    def test_checkpoint_survives_new_process_with_flux_remainders_and_particles(self):
        for model in ['spatial','secretory']:
            self.execute(model,f'{model}-prefix',ticks=73)
            resumed,run,_=self.execute(model,f'{model}-resumed',ticks=167,extra=['--resume',self.work/f'{model}-prefix-checkpoint.json'])
            complete,whole,_=self.execute(model,f'{model}-full')
            self.assertEqual(resumed['metrics']['final_state_hash'],complete['metrics']['final_state_hash'])
            self.assertEqual(run['frames'][-1],whole['frames'][-1])

    def test_observation_cadence_keeps_complete_final_state(self):
        for stride in [1,37,240]:
            model=ROOT/'examples/spatial.json';output=self.work/f'cadence-{stride}.json'
            p=subprocess.run([str(ENGINE),'--model',str(model),'--ticks','240','--sample-every',str(stride),'--output',str(output)],capture_output=True,text=True,timeout=30)
            self.assertEqual(p.returncode,0,p.stderr);value=json.loads(p.stdout)['metrics']['final_state_hash']
            if stride==1:expected=value
            self.assertEqual(value,expected)

    def test_live_rewind_replays_fractional_doses_once_and_invalid_batches_are_atomic(self):
        with NativeBridge(ENGINE,ROOT/'examples/spatial.json') as bridge:
            self.command(bridge,'step',ticks=60)
            dose=self.command(bridge,'inputs',inputs=[{'domain':'cytosol','species':'protein','delta':.125,'position':[-5.5,.5,0]}])
            expected=self.command(bridge,'step',ticks=180)
            self.command(bridge,'seek',tick=40)
            replay=self.command(bridge,'step',ticks=200)
            self.assertEqual(replay['state'],expected['state'])
            self.assertEqual(sum(replay['state']['field_state']['external_in']),125000)
            old=self.command(bridge,'seek',tick=80)
            bad=bridge.request({'op':'inputs','inputs':[{'domain':'cytosol','species':'protein','delta':10},{'domain':'cytosol','species':'protein','delta':-1e6}]})
            self.assertFalse(bad['ok']);self.assertEqual(bad['state'],old['state']);self.assertEqual(bad['session'],old['session'])
            branch=self.command(bridge,'inputs',inputs=[{'domain':'cytosol','species':'protein','delta':.5}])
            self.assertEqual(branch['session']['frontier_tick'],80);self.assertGreater(branch['session']['generation'],old['session']['generation'])
            self.assertFalse(bridge.request({'op':'seek','tick':240})['ok'])
            self.assertEqual(sum(dose['state']['field_state']['external_in']),125000)

    def test_glucose_withdrawal_stops_release_and_readdition_restarts_it(self):
        with NativeBridge(ENGINE,ROOT/'examples/secretory.json') as bridge:
            initial=self.command(bridge,'step',ticks=400)
            ids=initial['manifest']['transition_ids'];release=ids.index('V.release')
            self.assertGreater(initial['state']['firing_counts'][release],0)
            layout=initial['manifest']['field_layout'];outside=next(d for d in layout['domains'] if d['id']=='outside')
            glucose=next(i for i,f in enumerate(layout['fields']) if initial['model']['species'][f['species']]=='glucose')
            amount=sum(initial['state']['field_state']['amounts'][glucose][n] for n in outside['nodes'])/1e6
            self.command(bridge,'inputs',inputs=[{'domain':'outside','species':'glucose','delta':-amount}])
            settled=self.command(bridge,'step',ticks=200)
            quiet=self.command(bridge,'step',ticks=100)
            self.assertEqual(quiet['state']['firing_counts'][release],settled['state']['firing_counts'][release])
            self.command(bridge,'inputs',inputs=[{'domain':'outside','species':'glucose','delta':300}])
            restarted=self.command(bridge,'step',ticks=200)
            self.assertGreater(restarted['state']['firing_counts'][release],quiet['state']['firing_counts'][release])
            insulin=next(i for i,f in enumerate(layout['fields']) if initial['model']['species'][f['species']]=='insulin')
            surface=next(i for i,m in enumerate(layout['membranes']) if m['id']=='cell_surface')
            self.assertGreater(restarted['state']['field_state']['membrane_net'][surface][insulin],0)


if __name__=='__main__':unittest.main()
