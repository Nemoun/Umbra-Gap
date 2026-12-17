// Generates the original, tileable museum textures and low-poly OBJ meshes.
// Run from any working directory with Node.js.
const fs = require('node:fs');
const path = require('node:path');
const assets = path.resolve(__dirname, '../assets');
const fixtures = path.resolve(__dirname, '../tests/fixtures/assets');
const legacyMeshes = new Set(['arch', 'column', 'crate', 'cypress', 'escutcheon', 'gable',
    'lamppost', 'rosette', 'shade', 'workbench']);
const legacyTexture = /^(?:gallery-[np][xyz]|(?:canvas|yew)(?:-normal)?|(?:exhibit|freight)-label)$/;
const tau = Math.PI * 2;
const tile = (n) => n - Math.floor(n);
const mix = (a, b, t) => a + (b - a) * t;
const smooth = (a, b, x) => {
    const t = Math.max(0, Math.min(1, (x - a) / (b - a)));
    return t * t * (3 - 2 * t);
};
const wave = (x, y, a, b, phase = 0) => Math.sin(tau * (x * a + y * b) + phase);
function noise(x, y, period, seed) {
    const sx = x * period;
    const sy = y * period;
    const ix = Math.floor(sx);
    const iy = Math.floor(sy);
    const at = (a, b) => {
        const i = (a + period) % period;
        const j = (b + period) % period;
        let hash = Math.imul(i + seed * 41, 0x1b873593) ^ Math.imul(j + seed * 83, 0x85ebca6b);
        hash = Math.imul(hash ^ (hash >>> 15), 0x27d4eb2d);
        return ((hash ^ (hash >>> 16)) >>> 0) / 0x80000000 - 1;
    };
    const u = smooth(0, 1, sx - ix);
    const v = smooth(0, 1, sy - iy);
    return mix(mix(at(ix, iy), at(ix + 1, iy), u), mix(at(ix, iy + 1), at(ix + 1, iy + 1), u), v);
}
function stone(x, y) {
    return 0.52 * noise(x, y, 4, 2) + 0.25 * noise(x, y, 9, 11) +
        0.15 * noise(x, y, 18, 7) + 0.08 * noise(x, y, 35, 8);
}
function mineral(x, y) {
    const cloud = stone(x, y);
    const warp = 0.24 * noise(x, y, 3, 4) + 0.09 * noise(x, y, 9, 9);
    const network = Math.abs(Math.sin(tau * (x - y + warp)));
    const vein = (1 - smooth(0.027, 0.13, network)) * (0.65 + 0.35 * noise(x, y, 5, 12));
    const joint = smooth(0.004, 0.015, Math.min(x, 1 - x, y, 1 - y));
    return {shade: 0.89 + 0.065 * cloud - 0.12 * vein - 0.30 * (1 - joint),
        height: 0.018 * cloud - 0.014 * vein - 0.030 * (1 - joint)};
}
function limestone(x, y) {
    const cloud = stone(x, y);
    // Running bond: broad dressed flags, recessed bevels and chipped corners.
    const row = Math.floor(y * 4);
    const col = Math.floor(x * 2 + 0.5 * (row % 2));
    const u = tile(x * 2 + 0.5 * (row % 2)), v = tile(y * 4);
    const dx = Math.min(u,1-u), dy = Math.min(v,1-v);
    const border = Math.min(dx * 1.65, dy, (dx + dy - 0.040) * 0.8);
    const bevel = smooth(0.008, 0.048, border);
    const slab = Math.cos(tau * ((col % 2) * 0.5 + row * 0.25));
    return {shade: 0.91 + 0.055 * slab + 0.075 * cloud - 0.23 * (1 - bevel),
        height: 0.013 * cloud - 0.018 * (1 - bevel)};
}
function brushed(x, y) {
    const grain = 0.50 * wave(x, y, 104, 1) + 0.23 * wave(x, y, 73, -2, 1.1) +
        0.17 * wave(x, y, 37, 1, 0.8) + 0.10 * wave(x, y, 9, 2, 1.8);
    return {shade: 0.91 + 0.11 * grain + 0.04 * stone(x, y), height: 0.0017 * grain};
}
function timber(x, y) {
    const warp = 0.095 * noise(x, y, 3, 19) + 0.03 * wave(x,y,1,1);
    const bands = Math.cos(tau * (y + warp) * 7);
    const growth = smooth(0.53, 0.83, bands);
    const knot = Math.hypot((x - 0.39) * 1.3, (y - 0.52) * 3.4);
    const rings = (1 - smooth(0.06,0.24,knot)) * Math.cos(78 * knot);
    return {shade: 0.95 + 0.055 * stone(x,y) - 0.085 * growth + 0.085 * rings,
        height: 0.0025 * (rings - growth)};
}
function fabric(x, y) {
    const weave = wave(x, y, 36, 0) * wave(x, y, 0, 36);
    return {shade: 0.94 + 0.028 * weave + 0.07 * stone(x, y), height: 0.0028 * weave};
}
const surfaces = {
    'teal-panel': [[43,101,101], (x,y) => ({shade: 0.96 + 0.07*stone(x,y) + 0.025*wave(x,y,2,0),
        height: 0.002*stone(x,y)})],
    canvas: [[191,167,119], fabric],
    slate: [[72, 88, 120], (x,y) => ({shade: 0.90 + 0.065 * noise(x,y,3,7), height: 0.0})],
    amber: [[129, 69, 31], () => ({shade: 1, height: 0})],
    scarf: [[169, 69, 48], fabric],
    yew: [[58, 105, 91], (x,y) => ({shade: 0.88 + 0.095 * noise(x,y,3,1), height: 0.0})],
    sandstone: [[193, 171, 133], (x,y) => ({shade: 0.96 + 0.035 * stone(x,y), height: 0.006 * stone(x,y)})],
    marble: [[177, 183, 184], mineral],
    limestone: [[152, 171, 173], limestone],
    plaster: [[124, 150, 157], (x, y) => ({shade: 0.94 + 0.10 * stone(x, y), height: 0.014 * stone(x, y)})],
    brass: [[177, 129, 69], brushed],
    steel: [[108, 124, 132], brushed],
    timber: [[167, 109, 64], timber],
    glass: [[156, 192, 191], () => ({shade: 1, height: 0})],
    charcoal: [[78, 91, 119], fabric],
    uniform: [[96, 131, 144], fabric],
    porcelain: [[56, 185, 161], (x, y) => ({shade: 0.88 + 0.11 * stone(x, y), height: 0.003 * stone(x, y)})],
    leather: [[114, 85, 66], fabric],
};
const size = 128;
function writeTga(name, pixels, width = size, height = size, channels = 3) {
    const header = Buffer.alloc(18);
    header[2] = 2;
    header.writeUInt16LE(width, 12);
    header.writeUInt16LE(height, 14);
    header[16] = channels * 8;
    header[17] = channels === 4 ? 8 : 0;
    fs.writeFileSync(path.join(legacyTexture.test(name) ? fixtures : assets, 'textures', name + '.tga'), Buffer.concat([header, pixels]));
}
function channel(value) { return Math.round(Math.max(0, Math.min(255, value))); }
// Alpha stores absolute perceptual roughness in linear space.
const roughnessMasks = {
    porcelain: (x,y) => 0.18 + 0.14 * smooth(-0.3,0.45,stone(x,y)) + 0.025 * wave(x,y,1,9),
    brass: (x,y) => 0.22 + 0.22 * smooth(-0.4,0.46,stone(x,y)) + 0.045 * wave(x,y,37,1),
    marble: (x,y) => 0.38 + 0.22 * smooth(0.025,0.13,Math.abs(Math.sin(tau*(x-y+0.24*noise(x,y,3,4)+0.09*wave(x,y,1,1))))) + 0.05*stone(x,y),
};
for (const [name, [base, texture]] of Object.entries(surfaces)) {
    const color = Buffer.alloc(size * size * 3);
    const roughness = roughnessMasks[name];
    const channels = roughness ? 4 : 3;
    const normal = Buffer.alloc(size * size * channels);
    for (let row = 0; row < size; ++row) {
        for (let column = 0; column < size; ++column) {
            const x = (column + 0.5) / size;
            const y = (row + 0.5) / size;
            const {shade} = texture(x, y);
            const h = 1 / size;
            const dx = (texture(tile(x + h), y).height - texture(tile(x - h), y).height) / (2 * h);
            const dy = (texture(x, tile(y + h)).height - texture(x, tile(y - h)).height) / (2 * h);
            const length = Math.hypot(dx, dy, 1);
            const index = (row * size + column) * 3;
            for (let c = 0; c < 3; ++c) color[index + c] = channel(base[2 - c] * shade);
            const n = (row * size + column) * channels;
            if (roughness) normal[n + 3] = channel(255 * roughness(x,y));
            normal[n] = channel((1 / length * 0.5 + 0.5) * 255);
            normal[n + 1] = channel((-dy / length * 0.5 + 0.5) * 255);
            normal[n + 2] = channel((-dx / length * 0.5 + 0.5) * 255);
        }
    }
    writeTga(name, color);
    writeTga(name + '-normal', normal, size, size, channels);
}

function writeMesh(name, build) {
    const lines = ['# Original Umbra Gap low-poly asset'];
    let vertex = 0;
    let normalIndex = 0;
    const face = (vertices, normals) => {
        for (const p of vertices) lines.push('v ' + p.map(x => x.toFixed(5)).join(' '));
        if (normals) {
            for (const n of normals) lines.push('vn ' + n.map(x => x.toFixed(6)).join(' '));
        }
        lines.push('f ' + vertices.map((_, i) => String(vertex + i + 1) +
            (normals ? '//' + (normalIndex + i + 1) : '')).join(' '));
        if (normals) normalIndex += normals.length;
        vertex += vertices.length;
    };
    build(face);
    fs.writeFileSync(path.join(legacyMeshes.has(name) ? fixtures : assets, 'models', name + '.obj'), lines.join('\n') + '\n');
}
function lathe(face, profile, ring) {
    const vertices = profile.map(([y, radius]) => ring.map(([x, z]) => [x * radius, y, z * radius]));
    for (let row = 1; row < vertices.length; ++row) {
        for (let i = 0; i < ring.length; ++i) {
            const next = (i + 1) % ring.length;
            face([vertices[row - 1][i], vertices[row][i], vertices[row][next], vertices[row - 1][next]]);
        }
    }
    face(vertices[0]);
    face(vertices.at(-1).slice().reverse());
}
const octagon = [[1,-0.76],[1,0.76],[0.76,1],[-0.76,1],[-1,0.76],[-1,-0.76],[-0.76,-1],[0.76,-1]];
const circle = (count) => Array.from({length: count}, (_, i) => [Math.cos(tau*i/count), Math.sin(tau*i/count)]);
writeMesh('bevel', face => lathe(face, [[-1,0.82],[-0.84,1],[0.84,1],[1,0.82]], octagon));
writeMesh('crate', face => lathe(face, [[-1,0.94],[-0.88,1],[-0.76,1],[-0.75,0.94],[0.75,0.94],
    [0.76,1],[0.88,1],[1,0.94]], octagon));
writeMesh('column', face => lathe(face, [[-1,1],[-0.88,1],[-0.82,0.80],[-0.69,0.70],
    [0.62,0.59],[0.72,0.73],[0.86,1],[1,1]], octagon));
writeMesh('plinth', face => lathe(face, [[-1,0.97],[-0.86,1],[-0.64,1],[-0.56,0.84],
    [0.66,0.84],[0.74,1],[0.92,1],[1,0.93]], octagon));
// In meridian space the outward normal is (dy, -dr). Creases use the
// tangent on their own side of the ring, including the inward-facing lip.
function turned(face, profile, sides, creases = []) {
    const ring = circle(sides);
    const point = (row, i) => [ring[i][0] * profile[row][1], profile[row][0], ring[i][1] * profile[row][1]];
    function normal(row, i, segment) {
        const a = profile[creases.includes(row) ? segment : Math.max(0, row - 1)];
        const b = profile[creases.includes(row) ? segment + 1 : Math.min(profile.length - 1, row + 1)];
        const dy = b[0] - a[0], dr = b[1] - a[1], len = Math.hypot(dy, dr);
        return [ring[i][0] * dy / len, -dr / len, ring[i][1] * dy / len];
    }
    for (let row = 0; row + 1 < profile.length; ++row) {
        for (let i = 0; i < sides; ++i) {
            const next = (i + 1) % sides;
            const corners = [[row,i],[row+1,i],[row+1,next],[row,next]];
            face(corners.map(([r,c]) => point(r,c)), corners.map(([r,c]) => normal(r,c,row)));
        }
    }
    face(ring.map((_,i) => point(0,i)));
    face(ring.map((_,i) => point(profile.length-1,i)).reverse());
}
writeMesh('vase', face => turned(face, [
    [-1,0.46],[-0.97,0.50],[-0.90,0.50],[-0.87,0.43],[-0.78,0.52],
    [-0.58,0.76],[-0.34,0.93],[-0.12,1],[0.08,0.99],[0.28,0.91],
    [0.43,0.76],[0.55,0.58],[0.65,0.43],[0.75,0.37],[0.85,0.38],
    [0.91,0.46],[0.95,0.54],[0.99,0.54],[1,0.45],[0.96,0.42],
    [0.85,0.31],[0.74,0.30],[0.63,0.36],[0.52,0.46]],32,[1,2,3,16,17,18]));

function prism(face, polygon, back, front) {
    const layer = z => polygon.map(([x,y]) => [x,y,z]);
    const a = layer(back), b = layer(front);
    face(a.slice().reverse());
    face(b);
    for (let i = 0; i < a.length; ++i) {
        const j = (i + 1) % a.length;
        face([a[i], a[j], b[j], b[i]]);
    }
}

// Each voussoir has a recessed joint. The projecting keystone catches moonlight.
writeMesh('arch', face => {
    const count = 13;
    const point = (angle, rx, ry) => [rx*Math.cos(angle), -1 + ry*Math.sin(angle)];
    for (let i = 0; i < count; ++i) {
        const a = Math.PI*(i+0.014)/count, b = Math.PI*(i+0.986)/count;
        const key = i === 6;
        prism(face, [point(a,1,key?2.14:2), point(b,1,key?2.14:2),
            point(b,0.79,1.47), point(a,0.79,1.47)], -0.9, key?1.16:1);
    }
});
writeMesh('lamppost', face => {
    lathe(face,[[-1,1.6],[-0.96,1.64],[-0.91,1.3],[-0.78,1.14],[-0.72,0.78],
        [-0.69,0.83],[-0.65,0.61],[0.77,0.48],[0.82,0.78],[0.86,0.54],[0.91,0.49]],circle(8));
    // Swept neck in local YZ, terminating above the lamp pivot.
    const neck = [[0.88,0],[0.99,0.22],[1.06,0.8],[1.08,1.55],[1.065,2.19],[1.02,2.5]];
    const rings = neck.map(([y,z],i) => {
        const a = neck[Math.max(i-1,0)], b = neck[Math.min(i+1,neck.length-1)];
        const angle = Math.atan2((b[1]-a[1])*0.12,(b[0]-a[0])*1.75);
        return circle(8).map(([x,v]) => [0.47*x,y-0.032*v*Math.sin(angle),z+0.47*v*Math.cos(angle)]);
    });
    for(let i=1;i<rings.length;i++) for(let j=0;j<8;j++){
        const k=(j+1)%8;
        face([rings[i-1][j],rings[i][j],rings[i][k],rings[i-1][k]]);
    }
    face(rings.at(-1).slice().reverse());
});
writeMesh('shade', face => lathe(face,[[-0.12,1.09],[0.06,1.12],[0.22,1.0],
    [0.76,0.55],[0.86,0.32],[1,0.30]],circle(8)));
writeMesh('lantern', face => lathe(face,[[-1,0.42],[-0.85,0.65],[-0.28,0.94],
    [0.08,0.91],[0.17,0.73]],circle(8)));

writeMesh('jacket', face => turned(face, [[-1,0.90],[-0.93,0.96],[-0.86,0.95],
    [-0.44,0.85],[0.08,0.91],[0.45,1.02],[0.66,1.09],[0.79,1.03],[0.90,0.78],[1,0.53]],
    16,[1,2]));
writeMesh('cap', face => {
    turned(face,[[-0.50,0.78],[-0.38,0.85],[-0.05,0.85],[0.02,0.91],
        [0.49,1.0],[0.71,0.94],[0.87,0.73],[0.95,0.48]],16,[1,2,3]);
    // Short, downturned visor projects toward the character's forward (+Z) axis.
    const visor = circle(16).map(([x,z]) => [0.86*x,-0.32-0.16*z,0.72+0.62*z]);
    const top = visor.map(([x,y,z]) => [x,y+0.11,z]);
    face(visor); face(top.slice().reverse());
    visor.forEach((p,i) => {
        const j = (i+1)%visor.length;
        face([p,top[i],top[j],visor[j]]);
    });
});
writeMesh('hood', face => turned(face,[[-1,0.69],[-0.83,0.91],[-0.60,0.98],
    [-0.12,1],[0.37,0.98],[0.63,0.87],[0.84,0.68],[0.96,0.42],[1,0.22]],16,[1]));

writeMesh('gable',face => prism(face,[[-1,-1],[1,-1],[1,-0.64],[0,1],[-1,-0.64]],-1,1));
writeMesh('cypress',face => {
    // Stagger each ring so the crown breaks into broad, uneven planes.
    const rings = [[-1,0.55],[-0.74,0.86],[-0.33,1],[-0.03,0.83],[0.28,0.78],[0.55,0.50],
        [0.75,0.36],[1,0.035]].map(([y,r],row) => circle(7).map(([x,z],col) => {
            const variation = 1 + 0.10 * Math.sin(col*4 + row*1.7);
            return [x*r*variation + 0.12*y, y + 0.06*r*Math.sin(col*2.4), z*r*variation];
        }));
    for(let i=1;i<rings.length;++i) for(let j=0;j<7;++j) {
        const k=(j+1)%7;
        face([rings[i-1][j],rings[i][j],rings[i][k]]);
        face([rings[i-1][j],rings[i][k],rings[i-1][k]]);
    }
    face(rings[0]); face(rings.at(-1).slice().reverse());
});

writeMesh('sleeve', face => turned(face,[[-1,0.65],[-0.91,0.80],[-0.79,0.80],[-0.74,0.75],
    [-0.43,0.82],[-0.06,0.91],[0.41,1],[0.68,0.99],[0.85,0.89],[1,0.58]],12,[1,2,3]));
writeMesh('rosette',face => {
    for(let i=0;i<8;i++){
        const a=i*tau/8, b=a+tau/16, c=a+tau/8;
        const polar=(r,t) => [r*Math.cos(t),r*Math.sin(t)];
        prism(face,[[0,0],polar(0.44,a),polar(i%2?0.78:1,b),polar(0.44,c)],-1,1);
    }
});

writeMesh('opal', face => {
    const flutes = circle(32).map(([x,z],i) => {
        const r = i % 2 ? 0.92 : 1;
        return [x*r,z*r];
    });
    lathe(face,[[-1,0.24],[-0.91,0.49],[-0.49,0.83],[0.20,1],[0.57,0.94],
        [0.80,0.68],[1,0.50]],flutes);
});
writeMesh('escutcheon', face => {
    // Stepped brass backplate behind the sconce. Raised mouldings catch grazing light.
    const outline = [[-0.72,-0.72],[-0.53,-0.72],[-0.53,-0.89],[0,-1],
        [0.53,-0.89],[0.53,-0.72],[0.72,-0.72],[0.72,0.54],[0.55,0.54],
        [0.55,0.76],[0,1],[-0.55,0.76],[-0.55,0.54],[-0.72,0.54]];
    for (let i=0;i<outline.length;i++) {
        const a=outline[i], b=outline[(i+1)%outline.length];
        const at=(p,r,z)=>[p[0]*r,p[1]*r,z];
        face([at(a,1,-1),at(b,1,-1),at(b,1,0),at(a,1,0)]);
        face([at(a,1,0),at(b,1,0),at(b,0.83,1),at(a,0.83,1)]);
        face([[0,0,1],at(a,0.83,1),at(b,0.83,1)]);
        face([[0,0,-1],at(b,1,-1),at(a,1,-1)]);
    }
});


// Prefilter the static gallery probe across cube seams. Each TGA stacks the
// mip faces vertically; unused columns are padding, never uploaded to GL.
function gallery(direction) {
    const [x,y,z] = direction;
    const sky = smooth(-0.15,0.95,y);
    const rgb = [0.054+0.038*sky,0.064+0.060*sky,0.080+0.13*sky];
    function windowPane(facing, horizontal, center, halfWidth, halfHeight, tint) {
        if (facing <= 0.05) return;
        const u = horizontal / facing, v = y / facing - center;
        const edge = Math.max(Math.abs(u)/halfWidth,Math.abs(v)/halfHeight);
        const frame = (1-smooth(0.95,1.02,edge)) *
            (0.09+0.91*smooth(0.018,0.035,Math.min(Math.abs(u),Math.abs(v))));
        for (let i=0;i<3;++i) rgb[i] += tint[i]*frame;
    }
    windowPane(-x,z-0.30*(-x),0.48,0.55,0.36,[2.7,4.6,7.4]);
    windowPane(z,x-0.46*z,0.24,0.28,0.30,[6.5,2.8,0.85]);
    return rgb;
}
const unit = a => { const length=Math.hypot(...a); return a.map(v=>v/length); };
const cubeAxes = [(u,v)=>[1,-v,-u],(u,v)=>[-1,-v,u],(u,v)=>[u,1,v],
    (u,v)=>[u,-1,-v],(u,v)=>[u,-v,1],(u,v)=>[-u,-v,-1]];
const faceNames = ['px','nx','py','ny','pz','nz'];
function filteredWindow(n, samples) {
    if (!samples.length) return gallery(n);
    const t = Math.abs(n[1]) < 0.99 ? unit([n[2],0,-n[0]]) : unit([0,-n[2],n[1]]);
    const b = [n[1]*t[2]-n[2]*t[1],n[2]*t[0]-n[0]*t[2],n[0]*t[1]-n[1]*t[0]];
    const sum = [0,0,0];
    let weight = 0;
    for (const [lx,ly,lz] of samples) {
        const c = gallery(n.map((v,i)=>lx*t[i]+ly*b[i]+lz*v));
        for(let i=0;i<3;++i) sum[i] += c[i]*lz;
        weight += lz;
    }
    return sum.map(v=>v/weight);
}
for (let face=0;face<6;++face) {
    const atlas = Buffer.alloc(size*(2*size-1)*3);
    for (let side=size,level=0;side>=1;side/=2,++level) {
        const samples = [];
        const rough = level/Math.log2(size);
        for (let j=0;level && j<128;++j) {
            const phi = tau*tile(j*0.61803398875), u = (j+0.5)/128;
            const h = Math.sqrt((1-u)/(1+(rough**4-1)*u));
            const z = 2*h*h-1, r = 2*h*Math.sqrt(1-h*h);
            if (z>0) samples.push([r*Math.cos(phi),r*Math.sin(phi),z]);
        }
        for(let y=0;y<side;++y) for(let x=0;x<side;++x) {
            const n = unit(cubeAxes[face](2*(x+0.5)/side-1,2*(y+0.5)/side-1));
            const rgb = filteredWindow(n,samples);
            const start = ((2*(size-side)+y)*size+x)*3;
            for(let i=0;i<3;++i) {
                const value=rgb[2-i]/8;
                atlas[start+i]=channel(255*(value<=0.0031308 ? 12.92*value : 1.055*value**(1/2.4)-0.055));
            }
        }
    }
    writeTga('gallery-'+faceNames[face],atlas,size,2*size-1);
}

// Screen-printed inventory and exhibit plates. Work in top-left design coordinates.
const type = {
    A:['01110','10001','11111','10001','10001'], C:['01111','10000','10000','10000','01111'],
    D:['11110','10001','10001','10001','11110'], E:['11111','10000','11110','10000','11111'],
    L:['10000','10000','10000','10000','11111'], N:['10001','11001','10101','10011','10001'],
    O:['01110','10001','10001','10001','01110'], '0':['01110','11001','10101','10011','01110'],
    '7':['11111','00010','00100','01000','01000']
};
function printPlate(name, freight) {
    const w=256, h=160, pixels=Buffer.alloc(w*h*3);
    const ink=freight ? [49,58,58] : [32,74,76], paper=freight ? [221,165,73] : [224,205,157];
    function rect(x,y,width,height,color) {
        for(let j=y;j<y+height;++j) for(let i=x;i<x+width;++i){
            const k=((h-1-j)*w+i)*3;
            for(let c=0;c<3;++c) pixels[k+c]=color[2-c];
        }
    }
    function word(text,x,y,scale,color) {
        for(const letter of text) {
            type[letter].forEach((row,j)=>[...row].forEach((v,i)=>{
                if(v==='1') rect(x+i*scale,y+j*scale,scale,scale,color);
            }));
            x+=6*scale;
        }
    }
    rect(0,0,w,h,ink); rect(5,5,w-10,h-10,paper);
    if(freight) {
        word('07',19,34,16,ink);
        for(let j=0;j<14;++j) rect(218-j,37+j,2*j+1,1,ink);
        rect(213,50,11,42,ink); rect(200,100,38,5,ink);
        for(let i=0;i<9;++i) rect(18+25*i,130,15,8,ink);
    } else {
        rect(12,12,232,93,ink);
        for(let j=0;j<68;++j) {
            const t=j/67;
            const r=t<0.17 ? (t<0.05?16:11) : 10+23*Math.pow(Math.sin(Math.PI*(t-0.17)/0.83),0.78);
            rect(128-Math.round(r),23+j,Math.round(r)*2,1,[114,193,176]);
        }
        rect(35,57,40,2,paper); rect(181,57,40,2,paper);
        word('CELADON',46,120,4,ink);
    }
    writeTga(name,pixels,w,h);
}
printPlate('exhibit-label',false);
printPlate('freight-label',true);

// Joiner's bench inside the original table bounds. The narrow top and apron
// leave open space between the four splayed legs and the lower tool shelf.
writeMesh('workbench', face => {
    function board(x,y,z,w,h,d,splay=0) {
        const corners=[[-1,-1],[1,-1],[1,1],[-1,1]];
        const ring=(side)=>corners.map(([i,j])=>[x+i*w+side*splay,y+side*h,z+j*d]);
        const bottom=ring(-1),top=ring(1);
        face(bottom); face(top.slice().reverse());
        for(let i=0;i<4;++i) {
            const j=(i+1)%4;
            face([bottom[i],top[i],top[j],bottom[j]]);
        }
    }
    board(0,0.91,0,1,0.09,1);
    for(const x of [-0.78,0.78]) {
        board(x,0.72,0,0.065,0.13,0.89);
        for(const z of [-0.78,0.78]) board(x,-0.07,z,0.105,0.93,0.087,-0.05*Math.sign(x));
        board(x,-0.56,0,0.074,0.075,0.84);
    }
    for(const z of [-0.78,0.78]) board(0,0.72,z,0.83,0.13,0.06);
    for(const x of [-0.42,0,0.42]) board(x,-0.47,0,0.17,0.045,0.81);
});

// Optical assemblies point along local +Z, the same forward axis as spotlights.
function optic(face, profile, creases) {
    const forward = ([x,y,z]) => [x,-z,y];
    turned((vertices,normals) => face(vertices.map(forward), normals?.map(forward)),profile,24,creases);
}
writeMesh('optic-housing', face => optic(face, [
    [-1,0.50],[-0.91,0.63],[-0.82,0.63],[-0.73,0.54],[0.13,0.55],
    [0.21,0.68],[0.28,0.66],[0.37,0.70],[0.63,0.96],[0.71,1],
    [0.93,1],[1,0.89],[0.94,0.75]], [1,2,3,4,5,6,7,9,10,11]));
writeMesh('optic-lens', face => optic(face, [
    [-1,0.90],[-0.56,1],[0.18,0.97],[0.77,0.61],[1,0.20]], [1]));

// A split sleigh bell. The two lower cheeks leave a real opening along the
// meridian; the rolled equator and hanging eye are part of the brass mesh.
writeMesh('bell', face => {
    turned(face,[[-0.04,0.96],[-0.025,1],[0.045,1],[0.075,0.95],[0.29,0.88],
        [0.48,0.73],[0.62,0.49],[0.70,0.23],[0.73,0.17]],24,[1,2,3]);
    for (const side of [-1,1]) {
        function cheek(row,col,inner) {
            const a=(row/8)*1.50, b=col*Math.PI/16;
            const radius=(inner?0.87:0.96)*Math.cos(a);
            return [side*radius*Math.cos(b),-0.035-(inner?0.64:0.71)*Math.sin(a),
                side*(radius*Math.sin(b)+0.065*Math.sin(a))];
        }
        for (let r=0;r<8;++r) for(let c=0;c<16;++c) {
            const quad=[[r,c],[r,c+1],[r+1,c+1],[r+1,c]];
            face(quad.map(([i,j])=>cheek(i,j,false)));
            face(quad.slice().reverse().map(([i,j])=>cheek(i,j,true)));
        }
        for(let c=0;c<16;++c)
            face([cheek(8,c,false),cheek(8,c+1,false),cheek(8,c+1,true),cheek(8,c,true)]);
        for (const end of [0,16]) for(let r=0;r<8;++r) {
            const edge=[cheek(r,end,false),cheek(r+1,end,false),cheek(r+1,end,true),cheek(r,end,true)];
            face(end===0 ? edge : edge.reverse());
        }
    }
    const eye=(i,j)=>{
        const a=tau*i/20,b=tau*j/8;
        return [(0.239+0.071*Math.cos(b))*Math.cos(a),
            0.91+(0.26+0.071*Math.cos(b))*Math.sin(a),0.071*Math.sin(b)];
    };
    for(let i=0;i<20;++i) for(let j=0;j<8;++j)
        face([eye(i,j),eye(i+1,j),eye(i+1,j+1),eye(i,j+1)]);
});
writeMesh('bell-ribbon',face=>{
    // Fold the strip through the eye and turn it outward so its tail reads in silhouette.
    const folds=[[0.06,1.12,-0.12],[0.14,1.23,-0.03],[0.23,1.16,0.13],
        [0.45,1.01,0.28],[0.76,0.98,0.55],[1.08,0.79,0.80],[1.30,0.73,0.98]];
    const edge=(i,side)=>{ const [x,y,z]=folds[i];return [x-0.045*side,y+0.13*side,z+0.05*side]; };
    for(let i=1;i<folds.length;++i) {
        const cloth=[edge(i-1,-1),edge(i-1,1),edge(i,1),edge(i,-1)];
        face(cloth); face(cloth.slice().reverse());
    }
});

// Original short bell strike with a softer second contact from the loose pellet.
const sampleRate=22050, samples=Math.round(0.72*sampleRate);
const wav=Buffer.alloc(44+samples*2);
wav.write('RIFF'); wav.writeUInt32LE(wav.length-8,4); wav.write('WAVEfmt ',8);
wav.writeUInt32LE(16,16); wav.writeUInt16LE(1,20); wav.writeUInt16LE(1,22);
wav.writeUInt32LE(sampleRate,24); wav.writeUInt32LE(sampleRate*2,28);
wav.writeUInt16LE(2,32); wav.writeUInt16LE(16,34); wav.write('data',36); wav.writeUInt32LE(samples*2,40);
function strike(t) {
    if(t<0) return 0;
    return (1-Math.exp(-t*1100))*(Math.sin(tau*1180*t)*Math.exp(-7*t)
        +0.45*Math.sin(tau*2940*t)*Math.exp(-12*t)+0.22*Math.sin(tau*4920*t)*Math.exp(-25*t));
}
for(let i=0;i<samples;++i) {
    const t=i/sampleRate, tail=Math.min(1,(samples-1-i)/240);
    wav.writeInt16LE(Math.round(7000*tail*(strike(t)+0.36*strike(t-0.058))),44+i*2);
}
fs.mkdirSync(path.join(assets,'audio'),{recursive:true});
fs.writeFileSync(path.join(assets,'audio','bell.wav'),wav);

writeMesh('glass-shard', face => {
    const a = [-0.76, -0.69, 0.11], b = [0.59,-0.42,-0.17];
    const c = [0.29,0.91,0.19], d = [0.48,-0.08,0.43];
    face([a,b,c]); face([a,d,b]); face([b,d,c]); face([c,d,a]);
});

writeMesh('impact-ring', face => {
    const ring = circle(48);
    // Four interruptions make the brass pulse readable over patterned floors.
    for (let i = 0; i < ring.length; ++i) {
        if (i % 12 === 0) continue;
        const a = ring[i], b = ring[(i+1) % ring.length];
        face([[a[0],0,a[1]],[a[0]*0.947,0,a[1]*0.947],
              [b[0]*0.947,0,b[1]*0.947],[b[0],0,b[1]]]);
    }
});

writeMesh('broken-bulb', face => {
    const ring = circle(16);
    const tips = [0.40,0.11,0.79,0.31,0.16,1.0,0.24,0.17,0.57,0.29,0.89,0.22,0.36,0.75,0.18,0.62];
    for (let i = 0; i < ring.length; ++i) {
        const j = (i+1) % ring.length;
        const a = ring[i], b = ring[j];
        const rim = [[a[0],a[1],-0.48],[b[0],b[1],-0.48],
                     [b[0],b[1],tips[j]],[a[0],a[1],tips[i]]];
        face(rim);
        face(rim.slice().reverse());
    }
});

const crack = Buffer.from(wav);
let breakSeed = 217;
for (let i = 0; i < samples; ++i) {
    const t = i/sampleRate;
    breakSeed = (Math.imul(breakSeed,1664525)+1013904223) >>> 0;
    const r = breakSeed/4294967296 * 2 - 1;
    const snap = 0.70*r*Math.exp(-46*t)*(1-Math.exp(-t*1000));
    const fragments = 0.19*strike(t-0.025) + 0.16*strike(t-0.079) + 0.08*strike(t-0.145);
    crack.writeInt16LE(Math.round(13200*(snap+fragments)*Math.min(1,(samples-1-i)/240)),44+i*2);
}
fs.writeFileSync(path.join(assets,'audio','glass-break.wav'),crack);
