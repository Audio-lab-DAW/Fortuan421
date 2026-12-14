// for: task CPS (checks the 48 built-in chord sets parse; node tools/edits/cps_library_check.js tools/edits/cmb_block.js)
// parse every built-in set outside the app and check the music: every chord reads, 16 per set, notes outside the key carry c/x/d
const fs=require('fs');const src=fs.readFileSync(process.argv[2],'utf8');
const a=src.indexOf('const CMB={'),b=src.indexOf('const cmbEn=');
const cut=src.slice(a,b);
const UI={cmb:{}};const cmbCfg=()=>UI.cmb;
eval(cut.replace(/const cmbLibOn[^\n]*\n/,'')+';globalThis.R={CMB_LIB,CMB_Q,CMB_SC,cmbLibSet,CMB_NF,CMB_LIBG}');
const {CMB_LIB:CL,CMB_Q:CQ,CMB_SC:CS,CMB_NF:CNF}=R;let bad=0;
console.log('sets',CL.length);
CL.forEach((L,k)=>{const s=R.cmbLibSet(k);const n=s.ch.filter(Boolean).length;const toks=L[3].split('/').map(r=>r.trim().split(/\s+/).length);
  if(n!==32||toks.some(t=>t!==8)){bad++;console.log('COUNT',L[0],n,toks)}
  const full=CS[s.cfg.ks][0].length<7?(CS[s.cfg.ks][0].includes(3)&&!CS[s.cfg.ks][0].includes(4)?CS.minor[0]:CS.major[0]):CS[s.cfg.ks][0];
  const key=new Set(full.map(x=>(x+s.cfg.kr)%12));const out=[];
  s.ch.slice(0,16).forEach((c,i)=>{const Q=CQ.find(q=>q[0]===c.q);const pcs=Q[3].map(x=>(c.r+x)%12);const off=pcs.filter(p=>!key.has(p));
    if(off.length&&!'cxd'.includes(s.fn[i]||'?'))out.push(CNF[c.r]+Q[1]+'.'+s.fn[i]+' ['+off.map(p=>CNF[p])+']');
    if(!s.fn[i])out.push('NOFN '+i)});
  if(out.length)console.log(L[0].padEnd(16),'|',L[1].padEnd(22),'|',out.join('  '))});
console.log('bad',bad,'names>12',CL.filter(L=>L[0].length>14).map(L=>L[0]),'dup',CL.length-new Set(CL.map(L=>L[0])).size);
