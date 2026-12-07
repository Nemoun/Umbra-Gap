// Generates the original, tileable museum textures and low-poly OBJ meshes.
// Run from any working directory with Node.js.
const fs = require('node:fs');
const path = require('node:path');
const assets = path.resolve(__dirname, '../assets');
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
function writeTga(name, pixels) {
    const header = Buffer.alloc(18);
    header[2] = 2;
    header.writeUInt16LE(size, 12);
    header.writeUInt16LE(size, 14);
    header[16] = 24;
    fs.writeFileSync(path.join(assets, 'textures', name + '.tga'), Buffer.concat([header, pixels]));
}
function channel(value) { return Math.round(Math.max(0, Math.min(255, value))); }
for (const [name, [base, texture]] of Object.entries(surfaces)) {
    const color = Buffer.alloc(size * size * 3);
    const normal = Buffer.alloc(color.length);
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
            normal[index] = channel((1 / length * 0.5 + 0.5) * 255);
            normal[index + 1] = channel((-dy / length * 0.5 + 0.5) * 255);
            normal[index + 2] = channel((-dx / length * 0.5 + 0.5) * 255);
        }
    }
    writeTga(name, color);
    writeTga(name + '-normal', normal);
}

function writeMesh(name, build) {
    const lines = ['# Original Umbra Gap low-poly asset'];
    let vertex = 0;
    const face = (vertices) => {
        for (const p of vertices) lines.push('v ' + p.map(x => x.toFixed(5)).join(' '));
        lines.push('f ' + vertices.map((_, i) => vertex + i + 1).join(' '));
        vertex += vertices.length;
    };
    build(face);
    fs.writeFileSync(path.join(assets, 'models', name + '.obj'), lines.join('\n') + '\n');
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
writeMesh('vase', face => lathe(face, [[-1,0.48],[-0.83,0.60],[-0.52,0.82],[-0.08,1],
    [0.31,0.91],[0.61,0.51],[0.78,0.40],[0.88,0.61],[1,0.59],[0.97,0.46],[0.71,0.36]], circle(12)));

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

writeMesh('jacket',face => lathe(face,[[-1,0.83],[-0.9,0.93],[-0.23,0.84],[0.39,1],
    [0.70,1.08],[0.86,0.96],[1,0.58]],octagon));
writeMesh('cap',face => {
    lathe(face,[[-0.44,0.77],[-0.38,0.96],[-0.25,1.04],[-0.12,0.85],[0.10,0.82],
        [0.61,0.96],[0.83,0.89],[1,0.52]],circle(10));
});
writeMesh('hood',face => lathe(face,[[-1,0.64],[-0.76,0.94],[-0.12,1],[0.56,0.92],
    [0.86,0.67],[1,0.36]],circle(10)));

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

writeMesh('sleeve',face => lathe(face,[[-1,0.59],[-0.86,0.83],[-0.26,0.86],[0.41,1.0],
    [0.75,0.93],[1,0.65]],circle(8)));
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
