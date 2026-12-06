/* Task PA: in-page cost of lane A full draws (play stopped): python3 tools/perf/pa/pa_run.py --play 0 "$(cat tools/perf/pa/pa_bench.js)" -> ms a call, all / without the grid lines / without the ruler */
(()=>{const run=(n)=>{const t=performance.now();for(let i=0;i<n;i++){V.x+=0.01;drawArr(false)}return (performance.now()-t)/n};run(20);const R={};
R.all=run(150);
const L=dsA1Lines,Rr=dsA1Ruler;dsA1Lines=function(){};R.noLines=run(150);dsA1Lines=L;
const q=window.dsA1Ruler;window.dsA1Ruler=function(){};R.noRuler=run(150);window.dsA1Ruler=q;
const sl=SECTXT;R.all2=run(150);
return R})()
