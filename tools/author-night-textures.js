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

const byte = value => Math.round(Math.max(0, Math.min(255, value)));

function writeTexture(name, channels, sample, size = 256) {
    const file = path.join(__dirname, '../assets/textures', `${name}.tga`);
    const pixels = Buffer.alloc(18 + size * size * channels);
    pixels[2] = 2;
    pixels.writeUInt16LE(size, 12);
    pixels.writeUInt16LE(size, 14);
    pixels[16] = channels * 8;
    pixels[17] = channels === 4 ? 8 : 0;
    for (let y = 0; y < size; ++y) for (let x = 0; x < size; ++x) {
        const start = 18 + (y * size + x) * channels;
        const [r, g, b, a] = sample((x + .5) / size, (y + .5) / size);
        pixels[start] = byte(b);
        pixels[start + 1] = byte(g);
        pixels[start + 2] = byte(r);
        if (channels === 4) pixels[start + 3] = byte(a);
    }
    if (process.argv.includes('--check')) {
        if (!pixels.equals(fs.readFileSync(file))) throw Error(`Regenerate ${file}`);
    } else {
        fs.writeFileSync(file, pixels);
    }
}

for (const [name, sample] of Object.entries(finishes)) {
    writeTexture(`night-${name}`, 3, (u, v) => {
        const gray = sample(u, v);
        return [gray, gray, gray];
    });
}

// One repeat per metre, with four stone tiles. Alpha on the normal map
// stores roughness so the grout stays matte even under grazing light.
function stone(u, v) {
    const x = cycle(u) * 2, y = cycle(v) * 2;
    const tile = Math.floor(x) + 2 * Math.floor(y);
    const edge = 1 - Math.max(stripe(x, 1), stripe(y, 1));
    const ramp = Math.max(0, Math.min(1, (edge - .010) / .037));
    const bevel = ramp * ramp * (3 - 2 * ramp);
    const mineral = Math.sin(turn * (3*u + 2*v + .3*Math.sin(turn * 2*v))) *
        Math.cos(turn * (5*v - 2*u));
    const wear = Math.max(0, Math.cos(turn * (u + .15 * Math.sin(turn * v)))) ** 12 *
        Math.max(0, Math.sin(turn * v)) ** 6;
    return {
        height: bevel * (.006 + .00055 * mineral),
        shade: 86 + bevel * (39 + [0, 9, -5, 4][tile] + 5 * mineral + 9 * wear),
        roughness: .92 + bevel * (-.34 + .06 * mineral - .13 * wear),
    };
}

writeTexture('gallery-tile', 3, (u, v) => {
    const { shade } = stone(u, v);
    return [shade + 4, shade + 8, shade + 3];
});
writeTexture('gallery-tile-normal', 4, (u, v) => {
    const step = 1 / size;
    const x = (stone(u - step, v).height - stone(u + step, v).height) / (2 * step);
    const y = (stone(u, v - step).height - stone(u, v + step).height) / (2 * step);
    const scale = 127.5 / Math.hypot(x, y, 1);
    return [127.5 + x * scale, 127.5 + y * scale, 127.5 + scale, 255 * stone(u, v).roughness];
});

// M30b. A four-metre repeat keeps the same 256 texels/m as the 1 m gallery tile.
// Offset every other course by half a block. The even row count closes the seam.
const resolution = 1024;
const elevation = new Float32Array(resolution ** 2);
const finish = new Uint8Array(elevation.length);
writeTexture('gallery-ashlar', 3, (u,v) => {
    const row = Math.floor(v*6);
    const x = u*4 + .5*(row%2);
    const col = Math.floor(x)%4;
    const key = row*4+col;
    const edge = Math.min(.5-Math.abs(cycle(x)-.5), (.5-Math.abs(cycle(v*6)-.5))*2/3);
    const bevel = Math.min(1, Math.max(0,(edge-.002)/.012));
    const smooth = bevel*bevel*(3-2*bevel);
    const drift = Math.sin(key*39.31);
    const vein = Math.sin(turn*(5*u-7*v+.21*Math.cos(turn*(3*u+v))+.046*Math.sin(turn*(14*u+5*v)))+key);
    const fleck = Math.pow(Math.max(0,vein),12);
    const value = 78+smooth*(56+8*drift+6*fleck+2*vein);
    const i = Math.floor(v*resolution)*resolution+Math.floor(u*resolution);
    elevation[i] = smooth*(.0032+.00022*vein);
    finish[i] = 225-smooth*(99+12*drift+10*fleck);
    return [value+9+3*drift,value+6,value-3];
}, resolution);
writeNormal('gallery-ashlar');
function writeNormal(name) {
    writeTexture(name+'-normal',4,(u,v)=>{
        const x=Math.floor(u*resolution), y=Math.floor(v*resolution);
        const h=(a,b)=>elevation[((b+resolution)%resolution)*resolution+(a+resolution)%resolution];
        const dx=(h(x-1,y)-h(x+1,y))*resolution/8;
        const dy=(h(x,y-1)-h(x,y+1))*resolution/8;
        const k=127.5/Math.hypot(dx,dy,1);
        return [127.5+k*dx,127.5+k*dy,127.5+k,finish[y*resolution+x]];
},resolution);
}

// Four metre sheets. Use the same joint profile for the colour, relief and finish.
for(const wood of [true,false]) {
    const name=wood?'workshop-planks':'loading-slab';
    writeTexture(name,3,(u,v)=>{
        const rows=wood?16:2;
        const y=v*rows, row=Math.floor(y), x=u*2+(wood?.25*(row%4):0);
        const seed=Math.sin(13*row+Math.floor(x)%2*57);
        const edge=Math.min(2*Math.min(cycle(x),1-cycle(x)),4/rows*Math.min(cycle(y),1-cycle(y)));
        const t=Math.min(1,Math.max(0,(edge-.002)/(wood?.007:.014)));
        const bevel=t*t*(3-2*t);
        const i=Math.floor(v*resolution)*resolution+Math.floor(u*resolution);
        const grain=Math.sin(turn*(v*76+.47*Math.sin(turn*u+seed)+.12*Math.cos(turn*3*u))+seed*8);
        const fleck=Math.sin(turn*(49*u+73*v))*Math.sin(turn*(83*u-19*v));
        const scuff=Math.max(0,Math.sin(turn*(u*3-v*7)))**16 * Math.max(0,fleck);
        elevation[i]=bevel*((wood?.0022:.004)+.00028*(wood?grain:fleck));
        finish[i]=226-bevel*((wood?72:30)+seed*10+scuff*23);
        const k=bevel*(1+seed*.067+(wood?.046*grain:.039*fleck)-.09*scuff);
        return wood?[66+101*k,45+72*k,36+42*k]:[68+59*k,72+64*k,80+69*k];
    },resolution);
    writeNormal(name);
}
