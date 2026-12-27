// Original museum Foley. Same mono PCM format as author-museum-assets.js.
const fs = require('fs');
const path = require('path');
const rate = 22050, tau = 2*Math.PI;
let seed = 32;
const noise = () => (seed = (Math.imul(seed,1664525)+1013904223)>>>0)/2147483648-1;
const tone = (hz,t) => Math.sin(tau*hz*t);
const decay = (hz,t,k) => t<0 ? 0 : tone(hz,t)*(1-Math.exp(-900*t))*Math.exp(-k*t);
function write(name,seconds,peak,sample,loop=false) {
    const n = Math.round(rate*seconds), seam = loop ? 4410 : 0;
    const data = Float64Array.from({length:n+seam},(_,i)=>sample(i/rate,i));
    for (let i=0; i<seam; ++i) {
        const a = .5-.5*Math.cos(Math.PI*i/seam);
        data[i] = data[i]*a+data[i+n]*(1-a);
    }
    const scale = peak/data.reduce((m,x)=>Math.max(m,Math.abs(x)),.001);
    const wav = Buffer.alloc(44+2*n);
    wav.write('RIFF'); wav.writeUInt32LE(wav.length-8,4); wav.write('WAVEfmt ',8);
    wav.writeUInt32LE(16,16); wav.writeUInt16LE(1,20); wav.writeUInt16LE(1,22);
    wav.writeUInt32LE(rate,24); wav.writeUInt32LE(rate*2,28);
    wav.writeUInt16LE(2,32); wav.writeUInt16LE(16,34); wav.write('data',36); wav.writeUInt32LE(2*n,40);
    for (let i=0;i<n;++i) {
        const fade = loop ? 1 : Math.min(1,i/55,(n-1-i)/330);
        wav.writeInt16LE(Math.round(data[i]*scale*fade),44+2*i);
    }
    fs.writeFileSync(path.join(__dirname,'../assets/audio',name+'.wav'),wav);
}

// Shoe contact followed by sole friction. Guards have a harder heel.
function shoe(t,hz) {
    const scuff = Math.max(0,t-.042);
    return decay(hz,t,39)+.35*decay(hz*2.2,scuff,55)
        +noise()*(.54*Math.exp(-160*t)+.26*scuff*80*Math.exp(-37*scuff));
}
write('step',.22,3650,t=>shoe(t,128));
write('boot',.24,5100,t=>shoe(t,93)+.38*decay(820,t,92));

// Recirculating water with short, rising resonances from individual bubbles.
let flow=0, bass=0, bubbles=[];
write('fountain',8,7200,t=>{
    flow += .42*(noise()-flow);
    bass += .06*(flow-bass);
    if (noise()>.992) bubbles.push({start:t,hz:370+650*(1+noise())});
    bubbles = bubbles.filter(b=>t-b.start<.09);
    return (flow-bass)*(.45+.045*tone(.5,t))+bubbles.reduce((sum,b)=>{
        const age=t-b.start;
        return sum+.13*decay(b.hz*(1+1.4*age),age,65);
    },0);
},true);
seed = 126586339; // Keep the noise sequence for device and interaction cues stable.
write('monitor',2,1280,t=>tone(100,t)+.24*tone(300,t)+.11*tone(1200,t)*(.7+.3*tone(2,t)),true);
write('shutdown',.38,6200,t=>noise()*Math.exp(-75*t)+1.2*decay(810-700*t,t,10));
write('warning',.36,4200,t=>decay(960,t,23)+decay(960,t-.16,23));
write('online',.28,3950,t=>decay(490+760*t,t,14)+.3*noise()*Math.exp(-55*t));
write('lift',1.25,5200,t=>{
    const v=Math.max(0,Math.sin(Math.PI*t/1.2));
    return noise()*(Math.exp(-68*t)+Math.exp(-90*Math.abs(t-1.19)))+
        v*(.32*tone(135,t)+.095*tone(540,t)+.085*noise());
});
write('pickup',.9,6300,t=>decay(1050,t,6)+.3*decay(2518,t,9)+.2*decay(3800,t,18));
write('caught',.58,6500,t=>decay(195-76*t,t,6)+.43*decay(217-76*t,t,7)+.3*noise()*Math.exp(-15*t));
write('escape',.95,6100,t=>decay(640,t,5)+.55*decay(1281,t-.055,6)+.22*decay(1924,t-.1,8));
