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
    return {shade: 0.85 + 0.17 * cloud - 0.23 * vein - 0.30 * (1 - joint),
        height: 0.018 * cloud - 0.014 * vein - 0.030 * (1 - joint)};
}
function limestone(x, y) {
    const cloud = stone(x, y);
    const granular = noise(x, y, 57, 13);
    const joint = smooth(0.004, 0.014, Math.min(x, 1 - x, y, 1 - y));
    return {shade: 0.91 + 0.13 * cloud + 0.036 * granular - 0.32 * (1 - joint),
        height: 0.030 * cloud + 0.007 * granular - 0.028 * (1 - joint)};
}
function brushed(x, y) {
    const grain = 0.50 * wave(x, y, 104, 1) + 0.23 * wave(x, y, 73, -2, 1.1) +
        0.17 * wave(x, y, 37, 1, 0.8) + 0.10 * wave(x, y, 9, 2, 1.8);
    return {shade: 0.91 + 0.11 * grain + 0.04 * stone(x, y), height: 0.0017 * grain};
}
function timber(x, y) {
    const seam = smooth(0.011, 0.040, Math.min(tile(x * 3), 1 - tile(x * 3)));
    const warp = 1.7 * wave(x, y, 2, 1) + 0.4 * wave(x, y, 1, -2);
    const grain = Math.sin(tau * x * 23 + warp) + 0.44 * Math.sin(tau * x * 53 + warp * 1.3);
    return {shade: 0.87 + 0.095 * grain + 0.07 * wave(x, y, 2, 0) - 0.34 * (1 - seam),
        height: 0.0032 * grain - 0.028 * (1 - seam)};
}
function fabric(x, y) {
    const weave = wave(x, y, 36, 0) * wave(x, y, 0, 36);
    return {shade: 0.94 + 0.028 * weave + 0.07 * stone(x, y), height: 0.0028 * weave};
}
const surfaces = {
    marble: [[177, 183, 184], mineral],
    limestone: [[138, 145, 143], limestone],
    plaster: [[119, 131, 128], (x, y) => ({shade: 0.94 + 0.10 * stone(x, y), height: 0.014 * stone(x, y)})],
    brass: [[177, 129, 69], brushed],
    steel: [[108, 124, 132], brushed],
    timber: [[142, 102, 68], timber],
    glass: [[156, 192, 191], () => ({shade: 1, height: 0})],
    charcoal: [[76, 91, 101], fabric],
    uniform: [[95, 117, 126], fabric],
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
