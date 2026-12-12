// D2 local coordinates: right as seen from the garden, height, distance towards garden (m).
const {doors,windows} = require('./level-v2-data');
const [, ,x,n,width] = doors.find(d=>d[0]==='D2');
const [, ,wx,w0,w1] = windows.find(d=>d[0]==='W1');
if (width!==3.2 || wx!==x || Math.abs(n-w1+3.7)>.001 || n-w0!==-2.5)
    throw Error('Review the D2 facade layout');
const lines = ['# Umbra Gap | D2 moon gate, metres'];
const stone=27, trim=7, shade=22, gold=11, bronze=9, teal=16, ink=28, wood=24, glow=31;
const vertices=new Map(), normals=new Map();
const fmt=p=>p.map(v=>+v.toFixed(6)).join(' ');
for(let i=0;i<32;i++) lines.push('vt '+(i+.5)/32+' 0.5');
const lo=[Infinity,Infinity,Infinity], hi=lo.map(v=>-v);
const world=([u,y,d])=>[-d,y,u];
function index(map,tag,p) {
    const key=fmt(world(p));
    if(!map.has(key)) {
        map.set(key,map.size+1);
        lines.push(tag+' '+key);
    }
    return map.get(key);
}
// A shallow relief keeps the first-person eye outside the sconces even against
// the collision wall (0.15 m wall half-depth + 0.35 m capsule radius).
let facade=true;
function face(color,points,ns) {
    if (facade) {
        const scale=.46;
        points=points.map(([u,y,d])=>[u,y,d>.19 ? .19+(d-.19)*scale : d]);
        if (ns) ns=ns.map(([u,y,d])=>[u,y,d/scale]);
        if (points.some(p=>Math.abs(p[2])>=.48)) throw Error('Portal exceeds eye clearance');
    }
    // Reject any face whose projected bounds enter the clear openings.
    // The horizontal forecourt inlay stays outside the threshold.
    const overlaps=(u0,u1,y0,y1)=>points.some(p=>p[0]>u0+1e-6) && points.some(p=>p[0]<u1-1e-6)
        && points.some(p=>p[1]>y0+1e-6) && points.some(p=>p[1]<y1-1e-6);
    if(overlaps(-width/2,width/2,0,2.45) && !points.every(p=>p[1]<=.024 && p[2]>.15))
        throw Error('D2 passage obstructed by facade');
    if(overlaps(n-w1,n-w0,.95,2.4)) throw Error('W1 sightline obstructed by facade');
    const ids=points.map((p,i)=>{
        p.forEach((v,k)=>{lo[k]=Math.min(lo[k],v);hi[k]=Math.max(hi[k],v);});
        return index(vertices,'v',p)+'/'+(color+1)+(ns?'/'+index(normals,'vn',ns[i]):'');
    });
    lines.push('f '+ids.join(' '));
}
// Convex outline, counterclockwise. Chamfer the exposed lip with an inset ring.
function slab(c,outline,back,front,lip=0) {
    const ring=(z,t)=>outline.map(([a,b],i)=>{
        const dir=j=>{
            const [u,v]=outline[(i+j+outline.length)%outline.length];
            const len=Math.hypot(u-a,v-b);
            return [(u-a)/len,(v-b)/len];
        };
        const [l,h]=dir(-1),[r,k]=dir(1);
        return [a+t*(l+r),b+t*(h+k),z];
    });
    let prev=ring(back,0);
    face(c,[...prev].reverse());
    for (const next of lip?[ring(front-lip,0),ring(front,lip)]:[ring(front,0)]) {
        for(let i=0;i<next.length;i++) {
            const j=(i+1)%next.length;
            face(c,[prev[i],prev[j],next[j],next[i]]);
        }
        prev=next;
    }
    face(c,prev);
}
function rect(c,u,y,w,h,b,f,t=0) {
    slab(c,[[u-w/2,y],[u+w/2,y],[u+w/2,y+h],[u-w/2,y+h]],b,f,t);
}
const {sin,cos,PI}=Math;
function disk(c,u,y,r,b,f) {
    slab(c,Array.from({length:32},(_,i)=>[u+r*cos(i*PI/16),y+r*sin(i*PI/16)]),b,f);
}
function star(c,u,y,r,b,f) {
    for(let i=0;i<4;i++) {
        const a=i*PI/2;
        const tip=(x,y0)=>[u+x*cos(a)-y0*sin(a),y+x*sin(a)+y0*cos(a)];
        slab(c,[tip(0,0),tip(.23*r,-.23*r),tip(r,0),tip(.23*r,.23*r)],b,f);
    }
}
// Turn a profile around Y. Each band shares radial normals, with hard breaks at mouldings.
function turn(c,u,d,profile) {
    const count=20;
    const point=([y,r],i)=>[u+r*cos(i*2*PI/count),y,d+r*sin(i*2*PI/count)];
    for(let j=1;j<profile.length;j++) {
        const a=profile[j-1],b=profile[j];
        const normal=i=>[cos(i*2*PI/count),(a[1]-b[1])/(b[0]-a[0]),sin(i*2*PI/count)];
        for(let i=0;i<count;i++) {
            const k=(i+1)%count;
            face(c,[point(a,i),point(b,i),point(b,k),point(a,k)],
                [normal(i),normal(i),normal(k),normal(k)]);
        }
    }
    for(const end of [0,profile.length-1]) {
        const cap=Array.from({length:count},(_,i)=>point(profile[end],i));
        face(c,end?cap.reverse():cap);
    }
}
function frame(c,u,y,w,h,t,b,f) {
    for(const sign of [-1,1]) rect(c,u+sign*(w-t)/2,y,t,h,b,f,.009);
    for(const v of [y,y+h-t]) rect(c,u,v,w-2*t,t,b,f,.009);
}
function arch(c,u,y,rx,ry,t,b,f,count,gap=0) {
    for(let i=0;i<count;i++) {
        const p=(angle,dr)=>[u+(rx+dr)*cos(angle),y+(ry+dr)*sin(angle)];
        const a=i*PI/count+gap,z=(i+1)*PI/count-gap;
        slab(c,[p(a,0),p(a,t),p(z,t),p(z,0)],b,f,gap?.012:0);
    }
}

// Raised central bay and an amber-trimmed fanlight above the full rectangular clearance.
rect(teal,0,2.465,4.76,1.555,-.14,.234);
rect(ink,0,2.46,3.27,.047,.23,.25);
slab(ink,Array.from({length:29},(_,i)=>[1.62*cos(i*PI/28),2.47+.98*sin(i*PI/28)]),.24,.28);
for(let i=1;i<10;i++) {
    const a=i*PI/10;
    const p=(r,t)=>[1.62*r*cos(a+t),2.47+.98*r*sin(a+t)];
    slab(bronze,[p(.25,-.048),p(1,-.014),p(1,.014),p(.25,.048)],.28,.309);
}
arch(gold,0,2.47,.56,.38,.048,.28,.32,16);
arch(gold,0,2.47,1.59,.96,.065,.27,.35,24);
arch(stone,0,2.47,1.655,1.025,.29,.255,.425,15,.007);
slab(gold,[[-.12,3.4],[.12,3.4],[.19,3.86],[-.19,3.86]],.4,.485,.02);
rect(gold,0,2.457,3.36,.065,.25,.36,.012);
for(const s of [-1,1]) {
    const u=s*1.99;
    rect(ink,s*1.99,0,.752,2.47,.185,.26);
    rect(gold,s*1.649,0,.075,2.46,.25,.34,.012);
    rect(shade,u,0,.71,.16,.2,.59,.035);
    rect(trim,u,.155,.63,.32,.21,.55,.023);
    rect(stone,u,.455,.69,.11,.23,.59,.025);
    turn(stone,u,.36,[[.55,.30],[.64,.265],[.77,.24],[1.95,.208],[2.12,.235]]);
    turn(gold,u,.36,[[.65,.27],[.72,.27]]);
    turn(trim,u,.36,[[2.09,.24],[2.15,.28],[2.22,.29]]);
    rect(stone,u,2.21,.66,.19,.235,.61,.03);
    rect(gold,u,2.4,.71,.07,.26,.625,.014);
    // Folded double doors on the lobby side. Each stack covers only the solid pier.
    const a=s*2.01;
    rect(wood,a,0,.78,2.435,-.335,-.2,.02);
    rect(ink,a,0,.77,2.42,-.365,-.32);
    for(const [y,h] of [[.14,.59],[.84,1.45]]) {
        rect(wood,a,y,.62,h,-.39,-.36);
        frame(bronze,a,y,.62,h,.045,-.401,-.385);
    }
    rect(gold,s*1.81,.91,.078,.48,-.475,-.38);
    rect(trim,s*1.70,0,.17,2.45,-.24,.24);
}
rect(stone,0,2.459,4.9,.2,-.35,-.17);
rect(gold,0,2.65,4.96,.064,-.38,-.21);
rect(ink,0,2.72,4.76,.38,-.26,-.16);
for(let i=-2;i<=2;i++) star(gold,i*.42,2.91,i?.079:.15,-.32,-.25);

// Real W1 on the left, matching blind relief on the right.
for(const s of [-1,1]) {
    const u=s*3.1;
    rect(teal,u,2.44,1.52,.95,.16,.242);
    rect(ink,u,0,1.53,.87,.185,.252);
    frame(bronze,u,.19,1.26,.46,.038,.25,.282);
    rect(shade,u,0,1.58,.13,.24,.357,.02);
    rect(trim,u,.81,1.62,.136,.21,.4,.02);
    for(const side of [-1,1]) rect(trim,u+side*.66,.935,.12,1.57,.205,.339,.017);
    rect(stone,u,2.4,1.48,.125,.222,.36,.023);
    arch(trim,u,2.525,.61,.33,.127,.238,.337,9,.007);
    star(gold,u,2.68,.115,.245,.31);
    if(s===1) {
        rect(ink,u,.94,1.21,1.47,.185,.261);
        frame(gold,u,1.02,1.065,1.29,.04,.26,.295);
        // Stylized museum urn.
        for(const [y,h,w] of [[1.2,.08,.46],[1.28,.13,.24],[1.89,.16,.26],[2.05,.07,.49]])
            rect(gold,u,y,w,h,.262,.321,.014);
        slab(gold,[[u-.13,1.4],[u+.13,1.4],[u+.31,1.73],[u+.13,1.92],[u-.13,1.92],[u-.31,1.73]],.26,.32,.026);
    }
    rect(teal,s*4.02,0,.49,3.22,.13,.318,.025);
    rect(stone,s*4.02,0,.57,.46,.18,.389,.03);
    rect(trim,s*4.02,2.95,.59,.3,.18,.42,.03);
    // Brass wall sconces. Only the glass itself emits, no local light or fake floor patch.
    const lamp=s*2.255;
    rect(bronze,lamp,1.45,.19,.53,.245,.5,.026);
    turn(ink,lamp,.555,[[1.46,.048],[1.61,.17]]);
    turn(glow,lamp,.555,[[1.61,.133],[1.92,.17]]);
    turn(gold,lamp,.555,[[1.916,.2],[1.98,.197],[2.09,.05]]);
}
// Layered cornice, deep pediment, crescent in relief.
for (const s of [-1,1]) {
    rect(ink,s*3.24,3.2,2.04,.27,-.106,.382,.03);
    rect(trim,s*3.27,3.46,2.11,.13,-.116,.47,.026);
    rect(ink,s*3.29,3.585,2.16,.12,-.32,.54,.03);
    rect(trim,s*2.106,2.47,.265,1.41,.222,.353,.021);
    rect(gold,s*2.106,3.708,.34,.17,.25,.399,.015);
}
rect(teal,0,3.62,4.81,.4,-.34,.246);
rect(stone,0,3.88,5.12,.15,-.39,.51,.03);
rect(gold,0,4.03,5.35,.08,-.4,.54,.018);
rect(ink,0,4.11,5.54,.14,-.44,.6,.035);
slab(teal,[[-2.69,4.24],[2.69,4.24],[0,5.4]],-.32,.35);
for(const s of [-1,1]) {
    const strip=[[0,5.33],[2.8*s,4.11],[2.8*s,4.32],[0,5.54]];
    slab(stone,s===1?strip:strip.reverse(),-.39,.55,.02);
}
disk(gold,0,4.67,.443,.35,.485);
disk(ink,0,4.67,.39,.48,.52);
disk(gold,-.035,4.67,.294,.52,.56);
disk(ink,.062,4.73,.249,.56,.571);
star(gold,.13,4.73,.135,.57,.6);
for(const s of [-1,1]) {
    star(gold,s*.76,4.61,.135,.35,.43);
    star(gold,s*1.16,4.5,.077,.35,.42);
}
// A level stone apron with an inlaid compass. Stay below the walking surface tolerance.
facade=false;
rect(shade,0,-.04,4.54,.051,.18,2.25);
rect(ink,0,-.03,4.29,.044,.19,2.13);
rect(trim,0,-.02,4.16,.037,.2,2.065);
function inlay(c,r,y) {
    const ring=Array.from({length:24},(_,i)=>[r*cos(i*PI/12),y,1.13-r*sin(i*PI/12)]);
    face(c,ring);
}
inlay(bronze,.884,.019);
inlay(ink,.802,.021);
for(let i=0;i<8;i++) {
    const p=(r,a)=>[r*cos((i+a)*PI/4),.023,1.13-r*sin((i+a)*PI/4)];
    face(gold,[p(0,0),p(.24,-.5),p(i%2?.49:.74,0),p(.24,.5)]);
}
const size=hi.map((v,i)=>v-lo[i]);
module.exports={
    obj:lines.join('\n')+'\n',
    center:[x-(hi[2]+lo[2])/2,n-(hi[0]+lo[0])/2],
    bottom:lo[1],size:[size[2],size[1],size[0]],glow
};

