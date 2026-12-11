const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const looks = require('./level-v2-look');
const manifest = require('./import-manifest.json');

const root = path.join(__dirname, '..');
const incoming = path.join(root, 'assets', 'incoming');
const regions = Object.keys(looks);
const verify = process.argv[2] === '--check';
const budget = {models: 30, triangles: 2000};
const columns = 32;
const smoothingCosine = Math.cos(47 * Math.PI / 180);
const round = value => +value.toFixed(7);
const subtract = (a, b) => a.map((value,i) => value - b[i]);
const dot = (a, b) => a.reduce((sum,v,i) => sum + v*b[i],0);
const cross = (a,b) => [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const unit = vector => vector.map(v => v/Math.hypot(...vector));
const minOf = (points, axis) => Math.min(...points.map(p => p[axis]));
const maxOf = (points, axis) => Math.max(...points.map(p => p[axis]));

function checkedPath(relative, folder = incoming) {
    const file = path.resolve(folder, relative);
    const fromRoot = path.relative(incoming, file);
    if (!fromRoot || fromRoot.startsWith('..') || path.isAbsolute(fromRoot)) throw Error(`Input outside incoming: ${relative}`);
    return file;
}

function output(relative, content) {
    const file = path.join(root, relative);
    const bytes = Buffer.isBuffer(content) ? content : Buffer.from(content);
    if (verify) {
        if (!fs.existsSync(file) || !bytes.equals(fs.readFileSync(file))) throw Error(`Regenerate ${relative}`);
        return;
    }
    fs.mkdirSync(path.dirname(file), {recursive:true});
    fs.writeFileSync(file, bytes);
}

// The two source atlases in the approved manifest are non-interlaced RGBA8 PNG.
const atlasCache = new Map();
function readAtlas(file) {
    if (atlasCache.has(file)) return atlasCache.get(file);
    const png = fs.readFileSync(file);
    const width = png.readUInt32BE(16), height = png.readUInt32BE(20);
    if (png[24] !== 8 || png[25] !== 6 || png[28] !== 0) throw Error(`Expected RGBA8 PNG for ${file}`);
    const chunks = [];
    for (let i=8; i<png.length;) {
        const length = png.readUInt32BE(i);
        if (png.toString('ascii',i+4,i+8) === 'IDAT') chunks.push(png.subarray(i+8,i+8+length));
        i += length+12;
    }
    const rows = zlib.inflateSync(Buffer.concat(chunks));
    const stride = width*4;
    if (rows.length !== height*(stride+1)) throw Error(`Bad PNG dimensions for ${file}`);
    const data = Buffer.alloc(width*height*4);
    for (let y=0;y<height;y++) {
        const filter = rows[y*(stride+1)];
        for (let x=0;x<stride;x++) {
            const i=y*stride+x;
            const left=x>=4?data[i-4]:0, up=y?data[i-stride]:0, corner=x>=4&&y?data[i-stride-4]:0;
            const p=left+up-corner, a=Math.abs(p-left), b=Math.abs(p-up), c=Math.abs(p-corner);
            const delta=[0,left,up,(left+up)>>1,a<=b&&a<=c?left:b<=c?up:corner][filter];
            if (delta === undefined) throw Error(`Bad PNG filter for ${file}`);
            data[i]=rows[y*(stride+1)+x+1]+delta;
        }
    }
    const result = {width,height,data};
    atlasCache.set(file,result);
    return result;
}

function sample(atlas, corners) {
    const uv = [0,1].map(i => corners.reduce((sum,point) => sum+point.uv[i],0)/3);
    const x=Math.min(atlas.width-1,Math.max(0,Math.floor(uv[0]*atlas.width)));
    const y=Math.min(atlas.height-1,Math.max(0,Math.floor((1-uv[1])*atlas.height)));
    const i=(y*atlas.width+x)*4;
    return [atlas.data[i]/255,atlas.data[i+1]/255,atlas.data[i+2]/255];
}

function swatch(model, material, rgb) {
    const [r,g,b] = rgb;
    const label = material.toLowerCase();
    const lum = 0.2126*r+0.7152*g+0.0722*b;
    const value = Math.min(3,Math.floor(lum*4));
    if (model === 'poly-fountain' && b > r*1.14 && g > r*1.07) return 16 + value;
    if (/leaf|plant|carpet|pillow|fabric/.test(label) || (g>r*1.12 && g>b*.85)) return 12 + value;
    if (/wood|leather|cardboard/.test(label) || (r>g*1.12 && g>b*1.10)) return 8 + value;
    if (/metal|steel|screen/.test(label) || (b>r*1.17 && b>g*.99)) return 20 + value;
    return 4 + value;
}

function materials(file, library, target) {
    let material;
    for (const line of fs.readFileSync(checkedPath(library,path.dirname(file)),'utf8').split(/\r?\n/)) {
        const [tag,...words] = line.split('#')[0].trim().split(/\s+/);
        if (tag === 'newmtl') {
            material = {color:[.6,.6,.6]};
            target.set(words.join(' '),material);
        }
        if (tag === 'Kd') material.color = words.slice(0,3).map(Number);
        if (tag === 'map_Kd') material.atlas = readAtlas(checkedPath(words.join(' '),path.dirname(file)));
    }
}

// Project onto the dominant face plane, then remove ears in winding order.
function triangulate(face) {
    if (face.length === 3) return [face];
    const normal = face.reduce((sum,corner,i) => {
        const wedge = cross(corner.p,face[(i+1)%face.length].p);
        return sum.map((v,j) => v+wedge[j]);
    },[0,0,0]);
    const axis = normal.map(Math.abs).indexOf(Math.max(...normal.map(Math.abs)));
    const projected = face.map(corner => corner.p.filter((_,i) => i!==axis));
    const orient = (a,b,c) => (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
    const winding = Math.sign(projected.reduce((sum,a,i) => sum+orient([0,0],a,projected[(i+1)%face.length]),0));
    if (!winding) return [];
    const indices = face.map((_,i) => i);
    const triangles = [];
    while (indices.length > 3) {
        const ear = indices.findIndex((i,j) => {
            const prev = indices[(j+indices.length-1)%indices.length], next=indices[(j+1)%indices.length];
            const [a,b,c] = [prev,i,next].map(k=>projected[k]);
            if (winding*orient(a,b,c)<=1e-10) return false;
            return !indices.some(k => k!==prev && k!==i && k!==next &&
                [orient(a,b,projected[k]),orient(b,c,projected[k]),orient(c,a,projected[k])]
                    .every(side => winding*side>1e-10));
        });
        if (ear < 0) throw Error('Could not triangulate an OBJ face');
        const prev = indices[(ear+indices.length-1)%indices.length], next=indices[(ear+1)%indices.length];
        triangles.push([face[prev],face[indices[ear]],face[next]]);
        indices.splice(ear,1);
    }
    triangles.push(indices.map(i=>face[i]));
    return triangles;
}

function readModel(entry) {
    const file=checkedPath(entry.source);
    const positions=[], uv=[], palette=new Map(), triangles=[];
    let active='';
    const pick = (array,index) => array[index<0?array.length+index:index-1];
    for (const line of fs.readFileSync(file,'utf8').split(/\r?\n/)) {
        const [tag,...tokens]=line.split('#')[0].trim().split(/\s+/);
        if (tag==='v') positions.push(tokens.slice(0,3).map(Number));
        if (tag==='vt') uv.push(tokens.slice(0,2).map(Number));
        if (tag==='mtllib') materials(file,tokens.join(' '),palette);
        if (tag==='usemtl') active=tokens.join(' ');
        if (tag!=='f') continue;
        const corners=tokens.map(token=>{
            const [v,t]=token.split('/').map(Number);
            const point=pick(positions,v);
            if (!point || point.some(v=>!Number.isFinite(v))) throw Error(`Invalid vertex in ${entry.source}`);
            return {p:point,id:v>0?v:positions.length+v+1,uv:pick(uv,t)};
        });
        const material=palette.get(active) ?? {color:[.6,.6,.6]};
        for (const face of triangulate(corners)) {
            const [a,b,c]=face.map(corner=>corner.p);
            const area=cross(subtract(b,a),subtract(c,a));
            if (Math.hypot(...area)<1e-9) continue;
            const color=material.atlas && face.every(corner=>corner.uv) ? sample(material.atlas,face) : material.color;
            triangles.push({face,normal:unit(area),area,slot:swatch(entry.name,active,color)});
        }
    }
    return triangles;
}

function writeModel(entry) {
    let triangles=readModel(entry);
    if (!triangles.length || triangles.length>budget.triangles) throw Error(`Triangle budget: ${entry.name}`);
    const points=triangles.flatMap(t=>t.face.map(c=>c.p));
    const lows=[0,1,2].map(i=>minOf(points,i)), highs=[0,1,2].map(i=>maxOf(points,i));
    const center=[(lows[0]+highs[0])/2,lows[1],(lows[2]+highs[2])/2];
    const ratio=entry.height/(highs[1]-lows[1]);
    if (!(ratio>0) || !Number.isFinite(ratio)) throw Error(`Invalid height: ${entry.name}`);
    const inMetres=point=>subtract(point,center).map(v=>round(v*ratio));
    // Check the rounded, metre-space vertices against the runtime OBJ loader's threshold.
    triangles=triangles.filter(({face})=>{
        const [a,b,c]=face.map(corner=>inMetres(corner.p));
        return Math.hypot(...cross(subtract(b,a),subtract(c,a)))>1.1e-7;
    });
    const neighbors=new Map(), indices=new Map();
    const lines=[`# ${entry.name} by ${entry.credit}, ${entry.license}`,
        `# Converted to metres, P3 palette coordinates, bottom-centred`, 'mtllib decor-palette.mtl', 'usemtl decor-palette'];
    const key=corner=>corner.p.map(round).join(',');
    for (const triangle of triangles) for (const corner of triangle.face) {
        const k=key(corner);
        if (!indices.has(k)) {
            indices.set(k,indices.size+1);
            lines.push(`v ${inMetres(corner.p).join(' ')}`);
            neighbors.set(k,[]);
        }
        neighbors.get(k).push(triangle);
    }
    for (let i=0;i<columns;i++) lines.push(`vt ${(i+.5)/columns} 0.5`);
    let next=1;
    for (const triangle of triangles.sort((a,b)=>a.slot-b.slot)) {
        const face=triangle.face.map(corner=>{
            const nearby=neighbors.get(key(corner)).filter(other=>dot(triangle.normal,other.normal)>=smoothingCosine);
            const smooth=nearby.reduce((sum,other)=>sum.map((v,i)=>v+other.area[i]),[0,0,0]);
            lines.push(`vn ${unit(smooth).map(round).join(' ')}`);
            return `${indices.get(key(corner))}/${triangle.slot+1}/${next++}`;
        });
        lines.push(`f ${face.join(' ')}`);
    }
    output(`assets/models/imported/${entry.name}.obj`,lines.join('\n')+'\n');
    return {triangles:triangles.length,size:highs.map((v,i)=>round((v-lows[i])*ratio))};
}

const srgb = value => Math.round(255 * Math.max(0,Math.min(1,
    value <= .0031308 ? value*12.92 : 1.055*value**(1/2.4)-.055)));

function writePalette() {
    const size=128, tga=Buffer.alloc(18+size*size*3);
    tga[2]=2;
    tga.writeUInt16LE(size,12);
    tga.writeUInt16LE(size,14);
    tga[16]=24;
    for (let y=0;y<size;y++) {
        const colors=looks[regions[Math.floor(y*regions.length/size)]].palette;
        const [wall,floor,trim,secondary]=colors;
        const roles=[wall,floor,trim,secondary,
            [.035,.19,.20],floor.map(v=>v*.68+.032),trim.map(v=>v*.48+.12),wall.map(v=>v*.42)];
        for (let x=0;x<size;x++) {
            const slot=Math.floor(x*columns/size);
            const color=roles[Math.floor(slot/4)].map(v=>srgb(v*[.44,.68,1,1.29][slot%4]));
            const i=18+(y*size+x)*3;
            tga[i]=color[2]; tga[i+1]=color[1]; tga[i+2]=color[0];
        }
    }
    output('assets/textures/imported/p4-palette.tga',tga);
    output('assets/models/imported/decor-palette.mtl','newmtl decor-palette\nKd 1 1 1\nmap_Kd ../../textures/imported/p4-palette.tga\n');
}

if (process.argv.length>(verify?3:2) || manifest.length>budget.models ||
    new Set(manifest.map(asset=>asset.name)).size!==manifest.length ||
    manifest.some(asset=>!/^[a-z0-9-]+$/.test(asset.name))) throw Error('Invalid P4 manifest');
const data=Object.fromEntries(manifest.map(entry=>[entry.name,writeModel(entry)]));
writePalette();
output('assets/models/imported/catalog.json',JSON.stringify(data,null,2)+'\n');
console.log(`${manifest.length} models, ${Object.values(data).reduce((n,m)=>n+m.triangles,0)} triangles, one 128² palette`);
