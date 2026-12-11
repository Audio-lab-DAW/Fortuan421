class R extends AudioWorkletProcessor{constructor(o){super();const n=Math.max(128,o.processorOptions.n|0),sr=sampleRate;
 /* task CPX 3: a tiered ring. The newest minute is kept as it was played (32-bit float); minutes 2-3 as 16-bit (half the memory);
    anything older as 16-bit at half the sample rate (a quarter). Each frame moves down a tier once, when the tier above is full,
    so the cost is a few operations per frame and no allocation in the audio thread. 5 minutes take about 57 MB instead of 115 MB. */
 this.n=n;const A=Math.min(n,Math.round(60*sr)),B=Math.min(n-A,Math.round(120*sr)),C=Math.ceil((n-A-B)/2);
 this.nA=A;this.nB=B;this.nC=C;this.AL=new Float32Array(A);this.AR=new Float32Array(A);this.BL=new Int16Array(B);this.BR=new Int16Array(B);this.CL=new Int16Array(C);this.CR=new Int16Array(C);
 this.wA=0;this.wB=0;this.wC=0;this.fA=0;this.fB=0;this.fC=0;this.hOn=0;this.hl=0;this.hr=0;this.g=0;this.P=new Float32Array(Math.ceil(n/128));
 this.port.onmessage=e=>{const d=e.data;if(d.t==='get')this.get(Math.floor(d.n));else if(d.t==='peaks')this.peaks(d.b)}}
 static q(x){x*=16383;return x>32767?32767:x<-32767?-32767:x|0}
 pB(l,r){if(!this.nB){this.pC(l,r);return}if(this.fB===this.nB){const k=this.wB;this.pC(this.BL[k]/16383,this.BR[k]/16383)}else this.fB++;this.BL[this.wB]=R.q(l);this.BR[this.wB]=R.q(r);if(++this.wB===this.nB)this.wB=0}
 pC(l,r){if(!this.nC)return;if(!this.hOn){this.hl=l;this.hr=r;this.hOn=1;return}this.hOn=0;if(this.fC<this.nC)this.fC++;this.CL[this.wC]=R.q((this.hl+l)*.5);this.CR[this.wC]=R.q((this.hr+r)*.5);if(++this.wC===this.nC)this.wC=0}
 get(want){const have=this.fA+this.fB+this.fC*2,k=Math.max(0,Math.min(want,have)),L=new Float32Array(k),Rr=new Float32Array(k);let o=k-1;
  for(let i=0;i<this.fA&&o>=0;i++,o--){const j=(this.wA-1-i+this.nA*2)%this.nA;L[o]=this.AL[j];Rr[o]=this.AR[j]}
  for(let i=0;i<this.fB&&o>=0;i++,o--){const j=(this.wB-1-i+this.nB*2)%this.nB;L[o]=this.BL[j]/16383;Rr[o]=this.BR[j]/16383}
  let nl=o+1<k?L[o+1]:0,nr=o+1<k?Rr[o+1]:0;for(let i=0;i<this.fC&&o>=0;i++){const j=(this.wC-1-i+this.nC*2)%this.nC,a=this.CL[j]/16383,b=this.CR[j]/16383;L[o]=(a+nl)*.5;Rr[o]=(b+nr)*.5;o--;if(o<0)break;L[o]=a;Rr[o]=b;o--;nl=a;nr=b}
  this.port.postMessage({t:'buf',L,R:Rr},[L.buffer,Rr.buffer])}
 peaks(B){const np=this.P.length,fb=Math.floor(Math.min(this.g,this.n)/128),out=new Float32Array(B),wp=Math.floor(this.g/128);for(let j=0;j<B;j++){const s0=Math.floor(j*np/B),s1=Math.max(s0+1,Math.floor((j+1)*np/B));let m=0;for(let q=s0;q<s1;q++){const age=np-q;if(age>fb)continue;const ix=(wp-age+np*2)%np;if(this.P[ix]>m)m=this.P[ix]}out[j]=m}this.port.postMessage({t:'peaks',p:out,f:Math.min(1,this.g/this.n)},[out.buffer])}
 process(ins){const i=ins[0];if(i&&i.length&&i[0]){const l=i[0],r=i[1]||i[0],nA=this.nA;let m=0;for(let k=0;k<l.length;k++){const a=l[k],b=r[k],w=this.wA;
   if(this.fA===nA){if(this.nB||this.nC)this.pB(this.AL[w],this.AR[w])}else this.fA++;this.AL[w]=a;this.AR[w]=b;if(++this.wA===nA)this.wA=0;const x=Math.max(a<0?-a:a,b<0?-b:b);if(x>m)m=x}
  this.g+=l.length;this.P[Math.floor((this.g-1)/128)%this.P.length]=m}return true}}registerProcessor('al-retro',R)
