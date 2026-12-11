const fs = require('node:fs');
const path = require('node:path');
const size = 256;
const turn = 2 * Math.PI;
const cycle = x => x - Math.floor(x);
const stripe = (x, width) => Math.max(0, 1 - Math.min(cycle(x), 1 - cycle(x)) / width);

const finishes = {
    tile(u, v) {
        const x = u * 2, y = v * 2;
        const panel = (Math.floor(x) + Math.floor(y)) % 2;
        const seam = Math.max(stripe(x, .018), stripe(y, .018));
        const brush = Math.max(0, Math.cos(turn * (5 * u + 3 * v))) ** 18;
        return 244 - 12 * panel - 70 * seam + 5 * (1 - cycle(y)) - 4 * brush;
    },
    panel(u, v) {
        const seam = stripe(u, .013);
        const brush = Math.max(0, Math.sin(turn * (7 * u - 2 * v))) ** 20 *
            Math.max(0, Math.cos(turn * (3 * v + u))) ** 4;
        return 244 - 26 * seam + 7 * Math.cos(turn * v) - 9 * brush;
    },
    wood(u, v) {
        const plank = Math.floor(v * 4);
        const seam = stripe(v * 4, .035);
        const curve = .11 * Math.sin(turn * u) + .04 * Math.cos(turn * 2 * u);
        const stroke = Math.max(0, Math.cos(turn * (16 * v + curve))) ** 12 *
            Math.max(0, Math.sin(turn * (u + v))) ** 3;
        return 241 + [0, -13, 3, -7][plank] - 66 * seam - 13 * stroke + 6 * (1 - cycle(v * 4));
    },
};

for (const [name, sample] of Object.entries(finishes)) {
    const file = path.join(__dirname, '../assets/textures', `night-${name}.tga`);
    const pixels = Buffer.alloc(18 + size * size * 3);
    pixels[2] = 2;
    pixels.writeUInt16LE(size, 12);
    pixels.writeUInt16LE(size, 14);
    pixels[16] = 24;
    for (let y = 0; y < size; ++y) for (let x = 0; x < size; ++x) {
        const value = Math.round(Math.max(0, Math.min(255, sample((x + .5) / size, (y + .5) / size))));
        const start = 18 + (y * size + x) * 3;
        pixels.fill(value, start, start + 3);
    }
    if (process.argv.includes('--check')) {
        if (!pixels.equals(fs.readFileSync(file))) throw Error(`Regenerate ${file}`);
    } else {
        fs.writeFileSync(file, pixels);
    }
}
