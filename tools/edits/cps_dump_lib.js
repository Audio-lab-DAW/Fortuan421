// for: task CPS (prints the table of the 48 built-in chord sets for docs/chord-sets.md; node tools/edits/cps_dump_lib.js tools/edits/cmb_block.js [uses.json])
const fs=require('fs');const src=fs.readFileSync(process.argv[2],'utf8');
const a=src.indexOf('const CMB={'),b=src.indexOf('const cmbEn=');
const UI={cmb:{}};const cmbCfg=()=>UI.cmb;
eval(src.slice(a,b).replace(/const cmbLibOn[^\n]*\n/,'')+';globalThis.R={CMB_LIB,CMB_LIBG}');
const uses=process.argv[3]?JSON.parse(fs.readFileSync(process.argv[3],'utf8')):{};
const strip=t=>t.replace(/\.[hfsdcx]$/,'');
R.CMB_LIBG.forEach(([g],gi)=>{console.log('\n### '+g+'\n\n| Set | Key / scale | Row 1 (scale order) | Row 2 | Voicing, strum, note pads | Used for |\n|---|---|---|---|---|---|');
  R.CMB_LIB.slice(gi*8,gi*8+8).forEach(L=>{const f=L[2].split(','),r=L[3].split('/').map(x=>x.trim().split(/\s+/).map(strip).join(' '));
    console.log('| '+[L[0],L[1],r[0],r[1],f[1]+', '+(f[2]==='0'?'no strum':f[2]+' ms')+', '+f[3]+(f[7]==='0'?', root position':''),uses[L[0]]||''].join(' | ')+' |')})});
