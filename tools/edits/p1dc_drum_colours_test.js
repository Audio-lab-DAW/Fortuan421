// for: task P1DC  —  node tools/edits/p1dc_drum_colours_test.js [index.html]
const fs=require('fs'),s=fs.readFileSync(process.argv[2]||'index.html','utf8');
const grab=(start,end)=>{const i=s.indexOf(start);if(i<0)throw new Error('missing '+start);const j=s.indexOf(end,i);return s.slice(i,j+end.length)};
const lines=k=>{const i=s.indexOf(k);return s.slice(i,s.indexOf('\n',i))};
const src=[lines('const DTYPE='),grab('function defaultPads(){','})]}'),lines('const ensurePads='),
  'const P1={HUE:'+grab('HUE:[[','],\n').slice(4,-2)+'};',grab('function p1Col(c){','return best}'),
  grab('function p1dcCol(','return c>=4&&c<=63?c:tc}'),grab('function p1bPads(d,t){','p1Send(d,[0x90,n,c])}}}')].join('\n');
const sent=[];let b={dh:new Set()};
const f=new Function('p1b','p1bLane','p1Send',src+';return{p1bPads,DTYPE}');
const X=f(()=>b,()=>({on:Array(16).fill(false).map((_,k)=>k===0)}),(d,a)=>sent.push(a));
const t={color:'#3ecf8e',inst:{}},d={p1:{led:new Map()}};
const pad=(i)=>d.p1.led.get(36+(i>>2)*8+(i&3));
X.p1bPads(d,t);const P=t.inst.pads;let ok=true;const chk=(c,m)=>{if(!c){ok=false;console.log('FAIL',m)}};
chk(pad(0)===4,'kick selected -> pale red 4, got '+pad(0));
chk(pad(2)===9,'snare -> orange 9, got '+pad(2));
chk(pad(6)===29,'closed hat -> green 29, got '+pad(6));
chk(pad(5)===49,'tom -> purple 49, got '+pad(5));
chk(pad(13)===37,'crash -> cyan 37, got '+pad(13));
chk(d.p1.led.get(36+7*8)===5,'step lane on = selected pad colour red 5, got '+d.p1.led.get(92));
P[3].mute=true;P[4].type='off';b.dh.add(2);X.p1bPads(d,t);
chk(pad(3)===1,'muted -> 1');chk(pad(4)===0,'empty -> 0');chk(pad(2)===3,'hit -> white 3');
const n=sent.length;X.p1bPads(d,t);chk(sent.length===n,'no resend when nothing changed');
console.log(ok?'p1dc: ok':'p1dc: FAILED');process.exit(ok?0:1);
