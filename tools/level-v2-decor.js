const catalog = require('../assets/models/imported/catalog.json');
const { courtyardLanterns } = require('./level-v2-play');

const regions = ['A','B','C','D','F','G','H','I'];
const caps = {A:78,B:44,C:64,D:30,F:64,G:104,H:60,I:70};
const groups = Object.fromEntries(regions.map(name=>[name,[]]));
const used = new Set();
let id=7000;

function add(region,label,mesh,x,n,bottom,size,yaw,batch,swatch,maxDistance,opacity) {
    const [w,h,d]=size;
    const round=v=>+v.toFixed(5);
    groups[region].push({
        id:id++,position:[x,bottom+h/2,-n].map(round),halfSize:[w/2,h/2,d/2].map(round),
        yaw,brightness:1,collision:'none',visualOnly:true,
        decoration:{mesh,maxDistance,palette:regions.indexOf(region),swatch,batch,...(opacity?{opacity}:{})},
        ...(label==='梁'?{cutawayAbove:true}:{}),
    });
}
function mesh(region,name,points,batch,maxDistance=36,emissiveSwatch=-1) {
    const entry=catalog[name];
    if (!entry) throw Error(`Unknown imported prop: ${name}`);
    used.add(name);
    for (const [x,n,yaw=0,scale=1,bottom=0] of points) {
        add(region,name,name,x,n,bottom,entry.size.map((v,i)=>v*(Array.isArray(scale)?scale[i]:scale)),yaw,batch,-1,maxDistance);
        if (emissiveSwatch >= 0) groups[region].at(-1).decoration.emissiveSwatch = emissiveSwatch;
    }
}
function part(region,label,x,n,y,w,h,d,swatch,yaw=0,opacity) {
    add(region,label,'bevel',x,n,y,[w,h,d],yaw,4,swatch,44,opacity);
}
function proxy(region,x,n,y,w,h,d) {
    groups[region].push({id:id++,position:[x,y+h/2,-n],halfSize:[w/2,h/2,d/2],
        brightness:1,collision:'opaque',proxyOnly:true});
}

// Farther trees sit beyond the side walls, with the foreground kept open.
mesh('A','tree-oak',[[-29,6.32,25,.95],[-25,6.12,81,1.1],[-15,7.78,-33,1.24],[-7,6.59,8,.86],[-2,7.85,68,1.11]],1,65);
mesh('A','tree-pine-tall-a',[[-26,-1.12,5,1.17],[-18,7.75,42,.89],[-9,8.06,-40,1.17]],1,65);
mesh('A','tree-plateau',[[-22.5,6.45,-13,1.13],[-10.2,-.85,36,.96]],1,65);
mesh('B','tree-oak',[[.6,19.3,-55,.90],[2.3,24.25,30,1.04]],1,60);
mesh('B','tree-pine-tall-a',[[-.74,22.55,93,1.02]],1,60);
mesh('B','tree-plateau',[[.64,14.55,36,.89]],1,60);
mesh('A','plant-bush-small',[[-30.2,6.45,11],[-28.15,6.25,77,.8],[-24.2,6.5,21,1.2],[-20.1,6.62,38,.73],[-16.4,6.49,94],
    [-12.6,6.41,-21,1.2],[-7.8,6.48,53,.9],[-3.4,6.55,8,.77]],1,23);
mesh('B','plant-bush-small',[[.55,15.6,55],[1.3,17.6,-13,.83],[.78,20.1,30,1.06],[3.2,23.9,72,.96]],1,22);
mesh('A','plant-bush-detailed',[[-26.4,6.5,32],[-13.4,6.44,-42,.81],[-6.7,6.43,48,.76]],1,27);
mesh('B','plant-bush-detailed',[[.68,22.9,11,1.02],[2.2,24.1,-29,.88]],1,24);
mesh('A','hedge',[[-20.6,6.65,90,.7],[-8.8,6.66,90,.68]],1,42);
mesh('B','hedge',[[2.45,15.57,90,1],[3.22,15.59,89,.95],[4.0,15.57,91,.94],[4.8,15.58,90,1],[5.61,15.58,90,.99],[6.36,15.58,89,.94]],1,42);
mesh('A','flower-purple-b',[[-25.3,5.93,23,.8],[-25.01,5.99,46],[-24.83,5.88,11,.72]],1,18);
mesh('A','flower-yellow-a',[[-14.85,6.29,67],[-14.66,6.36,38,.83],[-14.45,6.33,-30,.74]],1,18);
mesh('B','flower-purple-b',[[.92,18.87,22],[1.24,18.95,-41,.78],[1.03,19.1,47,.85]],1,18);
mesh('B','flower-yellow-a',[[.84,23.08,10,.98],[1.04,23.23,-12,.78]],1,18);

mesh('A','pot-large',[[-25.04,6.0,18,.9],[-14.6,6.4,71,.78]],2,32);
mesh('B','pot-large',[[.97,19,90,.85],[.98,23.1,11,.8],[4.05,24.2,37,.84]],2,32);
mesh('A','lantern',courtyardLanterns,2,58,7); // Glass faces in the imported palette.
mesh('B','lantern',[[.6,13.75,10,.89],[1.45,23.65,-12,.95]],2,48);
mesh('A','path-stone',[[-29.5,2.4,56,.95,-.07],[-27.8,2.53,81,.73,-.054],[-25.3,2.65,46,.91,-.066],
    [-22.85,2.65,100,.76,-.052],[-20.3,2.10,110,.91,-.07],[-18.5,2.18,83,.78,-.061],
    [-15.05,2.44,43,.96,-.071],[-13.1,2.28,123,.75,-.055]],2,29);
mesh('B','path-stone',[[5.5,21.26,18,.9]],2,29);
mesh('A','stone-small-flat-a',[[-28.6,5.71,15],[-27.87,5.61,51,.8],[-25.85,6.62,0,.67],[-16.8,6.11,81,.8],
    [-8.1,6.4,72,.82],[-6.9,6.44,19,.68]],2,20);
mesh('B','stone-small-flat-a',[[1.82,23.8,18,.92],[2.1,23.78,75,.68]],2,20);
mesh('A','statue-head',[[-19.47,6.12,176,.92]],2,44);
const fountain = { x:-24.1, north:1.4, width:2.22, height:1.44 };
const fountainSize = [fountain.width, fountain.height, fountain.width];
mesh('A','poly-fountain',[[fountain.x,fountain.north,19,
    fountainSize.map((value,i)=>value/catalog['poly-fountain'].size[i])]],2,58);
groups.A.at(-1).decoration.fountainWater = true;
proxy('A',fountain.x,fountain.north,0,2.18,.45,2.18);
mesh('A','bench',[[-24.1,6.22,177],[-10.64,6.55,-178,.91]],2,36);
mesh('B','bench',[[.73,17.25,88],[.73,20.65,99,.93]],2,36);

mesh('C','bench',[[12.77,12.45,87,.98],[24.21,11.58,-4,.94]],3,37);
mesh('C','bench-cushion-low',[[21.73,11.55,0]],3,32);
mesh('G','bench-cushion-low',[[12.42,26.8,89],[12.45,32.2,93,.90]],3,30);
mesh('H','bench-cushion-low',[[12.55,43,94],[13.23,45.4,0,.90]],3,30);
mesh('C','potted-plant',[[13,12.05,11,.86],[17.1,18.25,42,.75,1.15],[24.75,11.65,25,.96]],3,26);
mesh('D','potted-plant',[[28.9,20.4,70,.83]],3,24);
mesh('B','sign',[[2.2,17.8,-25,.84]],3,32);
mesh('C','sign',[[13.33,12.75,-34,.88],[23.7,20.26,180,.91]],3,32);
mesh('G','sign',[[14.84,25.15,61,.9],[16.54,32.11,-40,.9]],3,32);
mesh('H','sign',[[22.94,43.3,28,.66]],3,28);
mesh('I','sign',[[29.08,48.6,-35,.87]],3,28);
mesh('F','bookcase-open-low',[[27.6,23.7,90],[32.2,33.6,178,.93]],3,29);
mesh('I','bookcase-open-low',[[27.3,46.58,-5],[29.19,46.62,6,.94],[31.02,46.61,-3,1.05]],3,42);
mesh('F','books',[[30.61,26.1,12,.9,.95],[30.95,25.5,50,.93,.95],[31.3,26.89,-15,.79,.95],
    [38.47,27.91,90,.75,.92],[31.45,33.6,2,.85,.83]],3,16);
mesh('G','books',[[16.44,28.29,58,.86,1.05]],3,24);
mesh('H','books',[[14.97,42.7,18,.76,.76]],3,21);
mesh('F','statue-ring',[[31.98,25.9,-16,.58,.95]],3,26);
mesh('G','statue-ring',[[16.13,26,60,.72,1.05]],3,36);
mesh('F','cardboard-box-closed',[[28.52,22.4,-7,.8],[29.07,22.31,13,.9],[28.56,22.47,11,.76,.384]],3,30);
mesh('I','cardboard-box-closed',[[4.7,53.6,-7,.94],[5.25,53.62,15,.83],[5.26,53.58,5,.58,.4],[14.55,53.55,23,1.1],
    [15.15,53.63,-11,.83],[14.55,53.57,13,.68,.529],[25.96,53.68,13,.73],[27.49,48.41,-10,.88],
    [21.8,53.51,12,1.03],[22.45,53.6,-13,.82],[21.79,53.52,5,.73,.492],[10.8,53.62,18,.94]],3,41);
mesh('I','cart',[[28.66,49.1,21,.94],[31.06,48.8,-35,.83]],3,50);
mesh('D','computer-screen',[[29.2,20.3,-2,.8,1.0],[30,20.28,17,.78,1.0]],3,30);
mesh('F','computer-screen',[[38.47,26.47,-68,.79,.92]],3,26);
mesh('D','lamp-square-ceiling',[[31.4,16.6,0,.88,2.81]],3,44);
mesh('G','lamp-square-ceiling',[[15.2,27.82,0],[23.64,32.2,14],[17.81,36.18,3]].map(([x,n,yaw])=>[x,n,yaw,1,3.82]),3,46);
mesh('H','lamp-square-ceiling',[[23.82,42.5,0,1.01,3.81]],3,44);
mesh('C','lamp-wall',[[12.39,13.9,90,1,2.02],[22.3,11.42,0,1.05,1.99]],3,38);
mesh('G','lamp-wall',[[12.28,25.8,90],[12.28,29.8,90],[12.28,34.2,90],[14,35.59,180]].map(([x,n,yaw])=>[x,n,yaw,.9,2.36]),3,37);
mesh('H','lamp-wall',[[12.27,41.4,90,1.09,2.30],[12.28,44.65,90,.9,2.35]],3,37);
mesh('G','statue-head',[[16.7,30.46,125,.49,1.05]],3,35);
mesh('H','statue-head',[[15.12,43.8,37,.47,.76]],3,33);
mesh('H','angel-statue',[[21.45,43.42,160,.89]],3,56);
proxy('H',21.45,43.42,0,.75,1.9,.82);
mesh('G','poly-vase',[[16.7,28.35,90,.78,1.12]],3,34);

// Scripted solid-looking details are mounted on existing walls or display bases.
id += 8; // Baseboards now belong to the regional mesh. Keep the P4 IDs stable.
part('A','门楣',9.73,10.9,2.48,2.82,.22,.24,25);
part('A','门柱',8.24,10.95,.03,.23,2.66,.25,6);
part('A','门柱',11.35,10.95,.03,.23,2.66,.25,6);
for (let i=0;i<9;i++) part('A','落叶',-29.5+i*1.7,5.38+Math.sin(i*3)*.25,.004,.095+(i%3)*.05,.035,.08,8+i%3,i*57);
part('B','花坛边缘',1.32,19.12,0,1.05,.21,.52,6,15);
part('B','花坛边缘',1.12,23.18,0,.91,.19,.44,6,-13);
id++; // Replaced by wall trim
part('C','接待台正面',19.6,15.04,.15,5.35,.72,.13,10);
part('C','接待台桌面',19.6,16.9,1.15,5.62,.09,3.7,11);
part('C','导览板',22.12,16.8,1.24,.61,.55,.10,26,75);
part('C','叠放资料盘',20.62,16.28,1.24,.66,.065,.43,22,9);
part('C','叠放资料盘',20.68,16.27,1.31,.55,.055,.33,25,-4);
part('C','墙面导览',22.55,20.73,1.48,2.25,.71,.11,27);
part('C','墙面导览图',22.55,20.66,1.54,2.08,.57,.04,13);
for (let i=0;i<4;i++) part('C','导览图线',22.26+i*.16,20.63,1.68+(i%2)*.14,.21,.045,.04,11,i*9-16);
id += 3; // Replaced by panel bays
part('C','门楣',12.16,17,2.49,.23,.19,3.11,26);
part('C','梁',19.8,13,3.24,14.8,.25,.19,21);
part('D','警示板',29.61,20.74,.83,1.28,.59,.09,10);
part('D','设备柜',29.52,20.48,0,1.72,1,.58,21);
proxy('D',29.52,20.48,0,1.61,1,.49);
part('D','线槽',30.59,20.81,.34,2.2,.071,.13,22);
part('D','门楣',27.1,18,2.50,.24,.22,2.52,21);
id++; // Replaced by wall trim
part('F','工作台缘',31.48,26.10,.92,2.36,.11,2.97,11);
part('F','工具墙',38.81,26.88,1.15,.095,.9,1.54,9);
for (let i=0;i<5;i++) part('F','工具',38.74,26.32+i*.25,1.33+Math.sin(i)*.09,.095,.31,.085,22,i%2 ? 21 : -8);
part('F','脚手架',31.35,33,.36,1.88,.08,.54,21);
part('F','脚手架',31.35,33,1.46,1.88,.08,.54,22);
for (const x of [30.47,32.25]) part('F','脚手架',x,33,0,.08,1.72,.08,21);
part('F','保护窗框',38.86,27.51,.9,.11,.092,2.82,10);
part('F','梁',32.95,27.42,3.36,11.88,.26,.23,21);
part('G','地毯',16.65,28.95,.007,4.37,.024,9.65,13,0);
part('G','矮岛柜',16.18,26.19,1.05,1.56,.17,1.36,23);
part('G','矮岛柜',16.18,26.19,1.22,1.5,.52,1.31,5,0,.19);
part('G','高罩柜',16.75,28.36,1.05,2.13,.16,.96,25);
part('G','高罩柜',16.75,28.36,1.21,2.08,.72,.89,4,0,.16);
part('G','壁柜',13.53,32.96,1.10,.84,.68,1.49,25);
part('G','壁柜',13.53,32.96,1.21,.76,.52,1.42,4,0,.23);
for (const x of [14.9,16.25,17.68]) {
    part('G','绳栏立柱',x,24.98,1.04,.095,.4,.095,26);
}
part('G','绳栏',16.28,24.98,1.29,2.81,.05,.055,14);
for (let i=0;i<3;i++) {
    part('G','画框',12.20,22.88+i*4.1,1.45,.09,1.04,1.55,27);
    part('G','壁画',12.26,22.88+i*4.1,1.59,.04,.76,1.31,14+i);
}
part('G','梁',19.61,26.03,3.96,14.85,.31,.28,22);
part('H','配展台',14.5,41.3,0,.84,.69,.78,6);
id++; // Stone exhibit medallion
part('H','展签',24.77,42.34,.12,.15,.62,.31,26,23);
part('H','画框',12.24,43.77,1.58,.09,1.11,1.70,27);
part('H','壁画',12.30,43.77,1.69,.035,.9,1.47,14);
id++; // Replaced by wall trim
part('H','梁',19.44,43.94,3.94,14.81,.32,.21,21);
part('I','货架',15.35,47.64,1.38,7.0,.12,.74,21);
for (const x of [12.02,14.26,16.85,18.67]) part('I','货架',x,47.30,.02,.105,2.36,.115,21);
for (let i=0;i<8;i++) part('I','警示线',23.2+i*.48,52.95,.003,.34,.018,.10,11,19);
for (const [x,n,yaw] of [[7.7,53.26,23],[13.88,53.19,-16],[17.43,52.95,6],[26.03,53.14,-20]]) {
    part('I','地面磨痕',x,n,.002,.43,.006,.12,5,yaw);
}
part('I','地面接缝',18.4,53.18,.001,15.8,.006,.032,3);
part('I','货位牌',27.42,53.79,1.49,1.26,.47,.082,10);
id++; // Replaced by wall trim
part('I','梁',15.52,51.2,3.38,30.84,.27,.19,21);

for (const [x,n] of [[-29,6.32],[-25,6.12],[-22.5,6.45],[-7,6.59],[-24.1,6.22],[-10.64,6.55]]) {
    proxy('A',x,n,0,.26,.51,.25);
}
for (const [x,n] of [[.73,17.25],[.73,20.65],[.6,19.3]]) {
    proxy('B',x,n,0,.22,.52,.28);
}
for (const x of [12.43,26.57]) {
    part('G','梁',x,26.03,3.80,.54,.45,.42,25);
}
const grassSites = {
    A:[[-30.7,1.2],[-27.1,6.05],[-25.5,5.95],[-22.7,6.62],[-21.0,5.75],[-18.1,1.45],
        [-14.9,6.63],[-11.55,5.94],[-8.35,1.22],[-5.9,6.38],[-3.5,1.45],[1.2,5.75]],
    B:[[.75,14.8],[1.4,18.4],[2.6,20.4],[1.3,22.6],[3.7,23.4],[6.5,18.9],[7.1,22.8],[10.4,23.2]],
};
for (const [region, sites] of Object.entries(grassSites)) {
    sites.forEach(([x,n], index) => {
        const width = .65 + (index % 5) * .11;
        add(region,'grass','grass-tuft',x,n,0,[width,.075+(index%3)*.018,width*.85],index*137,1,12+index%2,22);
    });
}
const portal = require('./author-portal');
add('C','D2','moon-portal',...portal.center,portal.bottom,portal.size,0,4,-1,60);
groups.C.at(-1).decoration.emissiveSwatch=portal.glow;
for (const [region,entities] of Object.entries(groups)) {
    if (entities.filter(entity=>entity.decoration).length>caps[region]) throw Error(`Over P4 instance budget in ${region}`);
}
if (used.size!==Object.keys(catalog).length) throw Error('Missing placements for P4 assets');
module.exports = groups;
