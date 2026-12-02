// Native field visualization only: no flux integration or threshold decisions.
import {hasFields, fieldUnit, domainConcentration, fieldSlice} from './field-data.mjs';
const $=id=>document.getElementById(id);
const pretty=n=>n.toLocaleString('de-DE',{maximumSignificantDigits:5});
function node(tag,text){const e=document.createElement(tag);if(text!==undefined)e.textContent=text;return e;}
export function createFieldView({onChange,translate,color}) {
  let run,frame,previous,slice,field=0,domain=0,z=0,max=1,automatic=false,visible=true,historyMode='concentration',membrane=0;
  const controls=['field-species','field-domain','field-z','field-visible','field-max','field-auto','field-history','field-membrane'];
  for(const id of controls) $(id).addEventListener('change',()=>{
    const oldField=field;field=Number($('field-species').value);domain=Number($('field-domain').value);z=Number($('field-z').value);
    visible=$('field-visible').checked;automatic=$('field-auto').checked;
    historyMode=$('field-history').value;membrane=Number($('field-membrane').value);
    if(oldField!==field){max=run.manifest.field_layout.fields[field].display_max;$('field-max').value=String(max);}
    else if(!automatic){const value=Number($('field-max').value);if(Number.isFinite(value)&&value>0)max=value;else $('field-max').value=String(max);}
    onChange();
  });
  $('field-panel').addEventListener('toggle',()=>{if(run)refresh(run,frame,previous);});
  function load(value){
    run=value;const active=hasFields(run);$('field-toolbar').hidden=$('field-panel').hidden=!active;
    document.querySelector('.simulation-grid').classList.toggle('field-model',active);
    if(!active)return;
    const l=run.manifest.field_layout;field=0;z=Math.floor(l.shape[2]/2);domain=l.domains.findIndex(d=>d.id==='cytosol');if(domain<0)domain=0;
    historyMode='concentration';membrane=0;$('field-history').value=historyMode;$('field-history').options[1].disabled=!l.membranes.length;
    $('field-membrane').replaceChildren();l.membranes.forEach((m,i)=>{const option=node('option',m.id);option.value=String(i);$('field-membrane').append(option);});$('field-membrane').disabled=!l.membranes.length;
    max=l.fields[0].display_max;automatic=false;visible=true;
    $('field-species').replaceChildren();l.fields.forEach((f,i)=>{const option=node('option',translate(run.model.species[f.species]));option.value=String(i);$('field-species').append(option);});
    $('field-domain').replaceChildren();l.domains.forEach((d,i)=>{const option=node('option',`${d.id} · ${d.mode==='mixed'?'gemischt':'räumlich'}`);option.value=String(i);$('field-domain').append(option);});
    $('field-domain').value=String(domain);$('field-z').max=String(l.shape[2]-1);$('field-z').value=String(z);$('field-z').disabled=l.shape[2]===1;
    $('field-max').value=String(max);$('field-auto').checked=false;$('field-visible').checked=true;
  }
  function refresh(value,state,prior){
    run=value;frame=state;previous=prior;if(!hasFields(run))return;
    const l=run.manifest.field_layout;
    slice=fieldSlice(run,frame,field,z);const peak=slice.values.reduce((a,b)=>Math.max(a,b),0);
    const scale=automatic?(peak||l.fields[field].display_max):max;
    $('field-max').disabled=automatic;
    $('field-z-value').textContent=`${pretty(slice.z)} µm`;
    $('field-gradient').style.background=`linear-gradient(90deg,#142c34,${color(run.model.species[l.fields[field].species],field)})`;
    $('field-scale-label').textContent=`0 — ${pretty(scale)} ${fieldUnit(run)} · ${automatic?'automatische':'feste'} Skala`;
    $('field-map-note').textContent=`Echter z-Schnitt · Maximum im Schnitt ${pretty(peak)} ${fieldUnit(run)}${peak>scale?' · Werte oberhalb der Skala sind gesättigt':''}. Standorte und Pakete werden nur in dieser Schicht gezeigt.`;
    $('field-panel-summary').textContent=`${l.domains.length} Räume · ${l.shape.join(' × ')} Voxel`;
    if(!$('field-panel').open)return;
    $('field-domain-values').replaceChildren();$('field-concentration-heading').textContent=`Konzentration (${fieldUnit(run)})`;
    l.domains.forEach((d,i)=>{const row=node('tr');const heading=node('th',`${d.id} · ${d.mode==='mixed'?'gemischt':'räumlich'}`);heading.scope='row';row.append(heading,node('td',pretty(d.volume_um3)));
      const amount=d.nodes.reduce((v,n)=>v+frame.field_state.amounts[field][n],0)/l.quanta_per_molecule;
      row.append(node('td',pretty(amount)),node('td',pretty(domainConcentration(run,frame,i,field))));$('field-domain-values').append(row);});
    $('field-sensors').replaceChildren();
    const sensors=frame.sensors.filter(s=>s.field===field);
    for(const s of sensors.slice(0,100)){const row=node('div');const value=node('span',`${pretty(s.value)} ${fieldUnit(run)} · ab ${pretty(s.min)}${s.max===null?'':` / unter ${pretty(s.max)}`}`);const badge=node('strong',s.passed?'erfüllt':'nicht erfüllt');badge.className=s.passed?'passed':'blocked';row.append(node('span',`${s.id} · ${run.model.compartments[s.compartment].id}`),value,badge);$('field-sensors').append(row);}
    if(!sensors.length)$('field-sensors').append(node('p','Keine Konzentrationsbedingung für diesen Stoff.'));
    if(sensors.length>100)$('field-sensors').append(node('p',`100 von ${sensors.length} Sensorbedingungen gezeigt.`));
    $('field-membranes').replaceChildren();
    l.membranes.forEach((m,i)=>{const row=node('tr'),rate=fluxRate(i);row.append(node('th',`${m.id} · ${l.domains[m.inside].id} → ${l.domains[m.outside].id}`),node('td',pretty(m.permeability[field])),node('td',pretty(frame.field_state.membrane_net[i][field]/l.quanta_per_molecule)),node('td',rate===null?'—':pretty(rate)));$('field-membranes').append(row);});
  }
  function fluxRate(membrane){
    if(!previous?.field_state||previous.tick>=frame.tick)return null;
    return (frame.field_state.membrane_net[membrane][field]-previous.field_state.membrane_net[membrane][field])/run.manifest.field_layout.quanta_per_molecule/((frame.tick-previous.tick)*run.manifest.tick_seconds);
  }
  function inSlice(position){if(!hasFields(run))return true;const l=run.manifest.field_layout,lo=l.min[2]+z*l.spacing[2];return position[2]>=lo&&position[2]<lo+l.spacing[2];}
  function draw(ctx,project){
    if(!hasFields(run)||!slice)return;
    const l=run.manifest.field_layout,hex=color(run.model.species[l.fields[field].species],field),rgb=[1,3,5].map(i=>parseInt(hex.slice(i,i+2),16));
    const scale=automatic?(slice.values.reduce((a,b)=>Math.max(a,b),0)||l.fields[field].display_max):max;
    if(visible)for(let y=0;y<slice.height;y++)for(let x=0;x<slice.width;x++){
      const v=slice.values[y*slice.width+x];if(v<=0)continue;const a=project([l.min[0]+x*l.spacing[0],l.min[1]+y*l.spacing[1],slice.z]);const b=project([l.min[0]+(x+1)*l.spacing[0],l.min[1]+(y+1)*l.spacing[1],slice.z]);
      ctx.fillStyle=`rgba(${rgb.join(',')},${.12+.68*Math.sqrt(Math.min(1,v/scale))})`;ctx.fillRect(a[0],b[1],b[0]-a[0]+.5,a[1]-b[1]+.5);
    }
    for(const d of l.domains){if(slice.z<d.min[2]||slice.z>=d.max[2])continue;const a=project(d.min),b=project(d.max),root=d.parent===null;
      ctx.strokeStyle=root?'#45616b':'#9ddcc7';ctx.lineWidth=root?1:1.6;ctx.setLineDash(root?[3,5]:[]);ctx.strokeRect(a[0],b[1],b[0]-a[0],a[1]-b[1]);ctx.setLineDash([]);
      ctx.fillStyle='#d5ece1';ctx.font='10px "Segoe UI", Arial';ctx.textAlign='left';ctx.fillText(d.id,a[0]+5,b[1]+13);
    }
    l.membranes.forEach((m,i)=>{const rate=fluxRate(i);if(!rate||!m.face_center||!inSlice(m.face_center))return;
      const a=project(m.face_center),p=m.face_center.map((v,d)=>v+m.face_normal[d]*(rate>0?1:-1)),b=project(p);const length=Math.hypot(b[0]-a[0],b[1]-a[1]);if(length<.1)return;
      const ux=(b[0]-a[0])/length,uy=(b[1]-a[1])/length,end=[a[0]+ux*17,a[1]+uy*17];ctx.strokeStyle='#e3f7d8';ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(a[0]-ux*8,a[1]-uy*8);ctx.lineTo(...end);ctx.stroke();ctx.beginPath();ctx.moveTo(end[0]-ux*6-uy*4,end[1]-uy*6+ux*4);ctx.lineTo(...end);ctx.lineTo(end[0]-ux*6+uy*4,end[1]-uy*6-ux*4);ctx.stroke();ctx.fillStyle='#e3f7d8';ctx.font='9px "Segoe UI", Arial';ctx.fillText(`${pretty(rate)} /s`,a[0]+8,a[1]-10);
    });
  }
  return {load,refresh,draw,inSlice,get domain(){return domain;},get field(){return field;},get z(){return z;},get historyMode(){return historyMode;},get membrane(){return membrane;}};
}
