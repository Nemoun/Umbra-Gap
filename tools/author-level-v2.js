const fs = require('node:fs');
const path = require('node:path');
const { regions, doors, windows, fixtures } = require('./level-v2-data');
const play = require('./level-v2-play');
const looks = require('./level-v2-look');
const decorations = require('./level-v2-decor');

const portalFile = path.join(__dirname, '../assets/models/moon-portal.obj');
const portal = require('./author-portal');
const output = path.join(__dirname, '../assets/levels/museum-v2.json');
const playOutput = path.join(__dirname, '../assets/levels/museum-v2-play.json');
const round = n => Number(n.toFixed(5));
const styles = {
    floor: [.52, 'opaque'], wall: [.68, 'opaque'], roof: [.63, 'opaque'],
    cover: [.43, 'opaque'], hedge: [.32, 'opaque'], glass: [.82, 'glass'],
    stripe: [.94, 'none'], door: [.36, 'opaque'],
};
// Floor, lower wall, upper wall, baseboard, opening trim, and wall-band height.
const finishes = {
    A: ['garden-path', 'sandstone', 'limestone', 'slate', 'limestone', .48],
    B: ['garden-path', 'sandstone', 'limestone', 'slate', 'limestone', .48],
    C: ['gallery-ashlar', 'teal-panel', 'plaster', 'slate', 'limestone', 1.13],
    D: ['gallery-ashlar', 'slate', 'plaster', 'charcoal', 'limestone', .96],
    F: ['workshop-planks', 'timber', 'plaster', 'slate', 'timber', 1.02],
    G: ['gallery-ashlar', 'teal-panel', 'plaster', 'slate', 'limestone', 1.13],
    H: ['gallery-ashlar', 'teal-panel', 'plaster', 'slate', 'limestone', 1.13],
    I: ['loading-slab', 'slate', 'plaster', 'charcoal', 'slate', .98],
};
function buildGeometry(regions, doors, windows, fixtures, overrides = new Map(), additions = [], stylized = false) {
    const entities = [];
    const entityIds = new Set();
    const gallerySpans = [];
    const regionalSpans = {};
    const finishCounts = new Map();
    function box(id, label, x0, x1, n0, n1, y0, y1, style, extra = {}) {
        if (entityIds.has(id) || !Number.isInteger(id) || id < 1) throw Error(`Invalid or duplicate ID: ${label} (${id})`);
        if (!(x0 < x1 && n0 < n1 && y0 < y1)) throw Error(`Invalid box dimensions: ${label}`);
        entityIds.add(id);
        const [brightness, collision] = styles[style];
        const lookSurface = id === 1247 ? 'lantern' : id === 55 || id === 372 ? 'control' :
            style === 'door' ? 'trim' : style === 'cover'
            ? (label.startsWith('F-') || id === 2 || id === 54 ? 'wood' : 'trim') : style;
        entities.push({ id, position: [(x0 + x1) / 2, (y0 + y1) / 2, -(n0 + n1) / 2].map(round),
            halfSize: [(x1 - x0) / 2, (y1 - y0) / 2, (n1 - n0) / 2].map(round), brightness, collision,
            ...(stylized && style !== 'glass' ? { lookSurface } : {}),
            ...(style === 'roof' ? { cutawayAbove: true } : {}), ...extra });
    }

    const openings = [
        ...doors.map(([name, axis, coordinate, center, width]) =>
            ({ name, axis, coordinate, min: round(center - width / 2), max: round(center + width / 2), low: 0, high: 2.45 })),
        ...windows.map(([name, axis, coordinate, min, max, low = .95, high = 2.40]) =>
            ({ name, axis, coordinate, min, max, low, high })),
    ];
    const edges = new Map();
    function wallFinish(region, axis, face, inward, start, end, y0, y1, thickness, material) {
        if (end - start < .025 || y1 - y0 < .015) return;
        const count = finishCounts.get(region.id) ?? 0;
        if (count >= 500) throw Error(`Wall finishes ran out of IDs: ${region.name}`);
        finishCounts.set(region.id, count + 1);
        const id = (region.name === 'G' ? 8600 : 10000 + region.id) + count;
        const lo = Math.min(face, face + inward * thickness);
        const hi = Math.max(face, face + inward * thickness);
        const bounds = axis === 'X' ? [lo, hi, start, end] : [start, end, lo, hi];
        box(id, 'wall-finish', ...bounds, y0, y1, 'wall',
            { lookSurface: 'regional-material', material, brightness: .9, visualOnly: true, collision: 'none' });
    }
    function edge(region, id, axis, coordinate, min, max, outside) {
        const key = `${axis}:${coordinate}`;
        if (!edges.has(key)) edges.set(key, []);
        edges.get(key).push({ region, id, axis, coordinate, min, max, outside });
    }

    for (const [index, region] of regions.entries()) {
        const materials = finishes[region.annexOf ?? region.name];
        for (const [part, [x0, x1, n0, n1]] of region.floor.entries()) {
            box(index === 0 && part === 0 ? 1 : region.id + part, `${region.name}-floor-${part}`,
                x0, x1, n0, n1, -.25, 0, 'floor', stylized
                    ? { lookSurface: 'regional-material', material: materials[0], brightness: .9 }
                    : { brightness: .50 + (index % 4) * .035 });
            if (region.ceiling || (index >= 2 && index <= 7)) {
                box(region.id + 10 + part, `${region.name}-ceiling`, x0, x1, n0, n1, region.height, region.height + .2, 'roof');
            }
            const id = region.id + 20 + part * 80;
            edge(region, id, 'X', x0, n0, n1, -1);
            edge(region, id + 20, 'X', x1, n0, n1, 1);
            edge(region, id + 40, 'N', n0, x0, x1, -1);
            edge(region, id + 60, 'N', n1, x0, x1, 1);
        }
    }

    // Each wall line is partitioned where room edges or apertures begin/end. One
    // wall owns a shared edge; the two rectangles of A have no dividing wall.
    const usedOpenings = new Map();
    const wallPieces = new Map();
    for (const line of edges.values()) {
        const { axis, coordinate } = line[0];
        const holes = openings.filter(hole => hole.axis === axis && hole.coordinate === coordinate);
        const cuts = [...new Set([...line, ...holes].flatMap(entry => [entry.min, entry.max]))].sort((a, b) => a - b);
        for (let index = 1; index < cuts.length; index++) {
            const start = cuts[index - 1];
            const end = cuts[index];
            const middle = (start + end) / 2;
            const owners = line.filter(entry => entry.min < middle && middle < entry.max);
            if (!owners.length || (owners.length === 2 && owners[0].region === owners[1].region)) continue;
            if (owners.length > 2) throw Error(`Overlapping room edges at ${axis}=${coordinate}, ${middle}`);
            const owner = owners[0];
            const shared = owners.length === 2;
            const low = coordinate - (shared ? .15 : owner.outside < 0 ? .30 : 0);
            const high = coordinate + (shared ? .15 : owner.outside > 0 ? .30 : 0);
            const height = Math.max(...owners.map(entry => entry.region.height));
            const hole = holes.find(entry => entry.min < middle && middle < entry.max);
            const wall = (y0, y1, style, a = low, b = high) => {
                const piece = wallPieces.get(owner.id) ?? 0;
                if (piece >= 20) throw Error(`Wall ran out of IDs: ${owner.region.name} ${owner.id}`);
                wallPieces.set(owner.id, piece + 1);
                const bounds = axis === 'X' ? [a, b, start, end] : [start, end, a, b];
                box(owner.id + piece, hole?.name ?? owner.region.name, ...bounds, y0, y1, style);
                if (!stylized || style !== 'wall') return;

                for (const side of owners) {
                    const [, lower, upper, base, trim, band] = finishes[side.region.annexOf ?? side.region.name];
                    const face = side.outside < 0 ? b : a;
                    // The west elevation beyond the garden wall still rises above its coping.
                    if (side.region.name === 'G' && axis === 'X' && coordinate === 12 && !shared && y1>2.8)
                        regionalSpans.B.push({axis,plane:a,inward:-1,start,end,low:Math.max(2.8,y0),high:y1,returnWall:true});
                    if (side.region.name === 'G') gallerySpans.push({
                        axis, plane:face, inward:-side.outside, start, end, low:y0, high:y1
                    });
                    else {
                        const room = side.region.annexOf ?? side.region.name;
                        const top = room === 'B' && axis === 'X' && face > 11 ? y1 : Math.min(side.region.height,y1);
                        if (top > y0) (regionalSpans[room] ??= []).push({
                            axis, plane:face, inward:-side.outside, start, end, low:y0, high:top
                        });
                    }
                    const finish = (from, to, bottom, top, thickness, material) =>
                        wallFinish(side.region, axis, face, -side.outside, from, to,
                            Math.max(y0, bottom), Math.min(y1, top), thickness, material);
                    finish(start, end, 0, band, .028, lower);
                    finish(start, end, band, side.region.height, .013, upper);
                    finish(start, end, .025, .145, .047, base);
                    finish(start, end, band - .04, band + .04, .052, lower);
                    if (hole) {
                        const sill = hole.low > 0 && y1 === hole.low;
                        finish(start, end, sill ? hole.low - .09 : hole.high,
                            sill ? hole.low : hole.high + .14, .08, trim);
                    } else {
                        for (const opening of holes) {
                            if (end === opening.min) finish(Math.max(start, end - .12), end,
                                opening.low, opening.high + .14, .068, trim);
                            if (start === opening.max) finish(start, Math.min(end, start + .12),
                                opening.low, opening.high + .14, .068, trim);
                        }
                    }
                }
            };
            if (!hole) {
                wall(0, height, 'wall');
            } else {
                usedOpenings.set(hole.name, (usedOpenings.get(hole.name) ?? 0) + end - start);
                if (hole.low > 0) {
                    wall(0, hole.low, 'wall');
                    wall(hole.low, hole.high, 'glass', (low + high) / 2 - .075, (low + high) / 2 + .075);
                }
                wall(hole.high, height, 'wall');
            }
        }
    }

    for (const opening of openings) {
        if (Math.abs((usedOpenings.get(opening.name) ?? 0) - opening.max + opening.min) > .00001) {
            throw Error(`Opening ${opening.name} does not match a wall`);
        }
    }
    for (const [id, label, ...shape] of fixtures) {
        const replacement = overrides.get(id);
        if (stylized && /^G-W0[34]/.test(label) && shape[6] === 'wall') {
            const [start,end,south,north,low,high] = shape;
            for (const inward of [-1,1]) gallerySpans.push({axis:'N', plane:inward<0?south:north,
                inward,start,end,low,high,internal:true});
        }
        if (stylized && /^(A-W0|D-W0|H-Booth|I-W0|I-Observation-End|I-Baffle)/.test(label) && shape[6]==='wall') {
            const [x0,x1,n0,n1,low,high] = replacement ?? shape;
            const vertical = x1-x0 < n1-n0;
            for (const inward of [-1,1]) regionalSpans[label[0]].push({
                axis:vertical?'X':'N', plane:vertical?(inward<0?x0:x1):(inward<0?n0:n1),
                start:vertical?n0:x0, end:vertical?n1:x1, low,high,inward,internal:true
            });
        }
        box(id, label, ...(replacement ? [...replacement, shape[7]] : shape));
    }
    for (const fixture of additions) {
        box(...fixture);
        const [, label, west, east, start, end, low, high] = fixture;
        if (stylized && /^W8-Guard-(Sill|Header)$/.test(label)) {
            for (const inward of [-1,1]) regionalSpans.A.push({axis:'X', plane:inward<0?west:east,
                inward,start,end,low,high,window:true});
        }
    }

    const spawn = ([x, north, yaw]) => ({ position: [x, 0, -north], yaw });
    const geometryFor = id => entities.filter(entity => entity.id >= id && entity.id < id + 500).map(entity => entity.id);
    const level = {
        playerSpawn: spawn(regions[0].spawn),
        regions: regions.filter(region => region.spawn).map(region => ({
            name: region.name, ...spawn(region.spawn),
            geometry: geometryFor(region.id).concat(regions.filter(annex => annex.annexOf === region.name)
                .flatMap(annex => geometryFor(annex.id))),
        })),
        exit: { position: [-.72, .6, -52.55], halfSize: [.43, .6, .65] },
        objective: { exhibit: 6, caseSwitch: 372 },
        entities: entities.sort((a, b) => a.id - b.id),
        lights: [{ source: 4, direction: [-.7, -.25, -.3], innerAngle: 20, outerAngle: 35, range: 20, intensity: 0, enabled: false }],
        guards: [],
    };
    for (const reference of [1, 2, 3, 4, 7, level.objective.exhibit, level.objective.caseSwitch, ...level.lights.map(light => light.source)]) {
        if (!entityIds.has(reference)) throw Error(`Missing referenced entity ${reference}`);
    }
    if (!entities.some(entity => entity.id === level.objective.exhibit && entity.exhibit)) throw Error('Invalid exhibit reference');
    return { level, geometryFor, gallerySpans, regionalSpans };
}

const { level } = buildGeometry(regions, doors, windows, fixtures);
const json = `${JSON.stringify({ levels: { 'museum-v2': level } }, null, 2)}\n`;
const playRegions = [...regions, play.observationRoom];
const { level: playLevel, geometryFor, gallerySpans, regionalSpans } = buildGeometry(playRegions, [...doors, play.observationDoor],
    [...windows.filter(([name]) => name !== 'W3'), ...play.moonWindows, play.observationWindow], fixtures, play.overrides, play.geometry, true);
const trimFile = path.join(__dirname, '../assets/models/gallery-trim.obj');
const trim = require('./author-gallery-trim')(gallerySpans);
if (playLevel.entities.concat(Object.values(decorations).flat()).some(e=>e.id===8900))
    throw Error('Gallery trim id already used');
playLevel.entities.push({id:8900,position:trim.center.map(round),halfSize:trim.half.map(round),
    brightness:1,collision:'none',visualOnly:true,
    decoration:{mesh:'gallery-trim',palette:5,swatch:-1,batch:4,maxDistance:40}});
const connected = ['A', 'B', 'C', 'D', 'F', 'G', 'H', 'I'];
const regionalFiles = new Map();
for (const [room, spans] of Object.entries(regionalSpans)) {
    const palette = connected.indexOf(room);
    const id = 8901 + palette;
    const mesh = 'trim-' + room.toLowerCase();
    if (palette<0 || playLevel.entities.concat(Object.values(decorations).flat()).some(e=>e.id===id))
        throw Error('Invalid regional trim: '+room);
    const model = require('./author-gallery-trim')(spans, require('./author-regional-trim')(room));
    regionalFiles.set(path.join(path.dirname(trimFile),mesh+'.obj'), model.obj);
    playLevel.entities.push({id,position:model.center.map(round),halfSize:model.half.map(round),
        brightness:1,collision:'none',visualOnly:true,
        decoration:{mesh,palette,swatch:-1,batch:4,maxDistance:60}});
}
const regionsAt = name => playRegions.filter(entry => entry.name === name || entry.annexOf === name);
function boundsFor([x0, x1, n0, n1], height) {
    return {
        position: [(x0 + x1) / 2, height / 2, -(n0 + n1) / 2].map(round),
        halfSize: [(x1 - x0) / 2, height / 2, (n1 - n0) / 2].map(round),
    };
}
function moonBounds(from, to) {
    const parts = connected.slice(Math.max(0, from - 1), to + 2).flatMap(regionsAt).flatMap(entry => entry.floor);
    return boundsFor([Math.min(...parts.map(part => part[0])), Math.max(...parts.map(part => part[1])),
        Math.min(...parts.map(part => part[2])), Math.max(...parts.map(part => part[3]))], 4.25);
}
const transitions = doors.slice(1, -1).map(([name, axis, coordinate, center, width], index) => {
    const first = connected[index];
    const second = connected[index + 1];
    const span = [center - width / 2, center + width / 2];
    const thickness = [coordinate - .32, coordinate + .32];
    const bounds = boundsFor(axis === 'X' ? [...thickness, ...span] : [...span, ...thickness], 3);
    // Local fixtures may use spare slots only when their light cannot reach a seam.
    for (const light of [...(play.localLights[first] ?? []), ...(play.localLights[second] ?? [])]) {
        const distance = Math.hypot(...bounds.position.map((center, i) =>
            Math.max(0, Math.abs(light.position[i] - center) - bounds.halfSize[i])));
        if (distance < light.range) throw Error(`Local light ${light.id} reaches ${name}`);
    }
    const lights = [...new Set([...play.activation[first][0], ...play.activation[second][0]])];
    const monitors = [...new Set([...play.activation[first][1], ...play.activation[second][1]])];
    if (lights.length > 4 || monitors.length > 2) throw Error(`Slot budget exceeded at ${name}`);
    const direction = axis === 'N' ? [0, 0, -1] : [first === 'F' ? -1 : 1, 0, 0];
    return { name: `${first}/${second}`, position: bounds.position, yaw: 0, transition: true,
        lookTransition: { from: first, to: second, axis: direction },
        bounds: [bounds], moonBounds: moonBounds(index, index + 1), lights, monitors };
});
// Bind the pools to the existing wall meshes. Room-only slots are never
// part of the adjacent seam unions, where all four exposure slots may be in use.
const sconces = {};
for (const room of ['C','G','H']) {
    sconces[room] = decorations[room].filter(e => e.decoration?.mesh === 'lamp-wall').map(e => {
        const [x,y,z] = e.position;
        // West, south and north walls respectively. The lens sits just below the shade.
        const [dx,dz] = e.yaw === 90 ? [1,0] : e.yaw === 180 ? [0,1] : [0,-1];
        return {id: 10000 + e.id, position: [x+.18*dx,y-.11,z+.18*dz].map(round),
            direction: [0,-1,0], innerAngle: 22, outerAngle: 33,
            range: 4.25, intensity: 4.2, color: [1,.68,.33], enabled: true, wallLamp: true};
    });
}
const playable = {
    ...playLevel, ...play.configuration,
    regionalLights: [...play.configuration.regionalLights, ...Object.values(sconces).flat()],
    entities:playLevel.entities.concat(Object.values(decorations).flat()).sort((a,b)=>a.id-b.id),
    regions: playLevel.regions.flatMap(region => {
        const parts = regionsAt(region.name);
        const [sharedLights, monitors] = play.activation[region.name];
        const locals = play.localLights[region.name] ?? [];
        const floors = parts.flatMap(entry => entry.floor.map(rect => ({ rect, height: entry.height })));
        const index = connected.indexOf(region.name);
        if (!looks[region.name]) throw Error(`Missing look for ${region.name}`);
        const base = { ...region, monitors, look: looks[region.name], moonBounds: moonBounds(index, index),
            geometry: parts.flatMap(entry => geometryFor(entry.id)) };
        const lamps = sconces[region.name] ?? [];
        if (region.name === 'G') {
            // 311 is centred at X=35 with a 12 m range. West of X=18 it
            // cannot contribute. Keep the puzzle lamp and moon in both halves.
            const work = play.configuration.regionalLights.find(light => light.id === 311);
            if (work.position[0]-work.range <= 18) throw Error('Workbench light reaches west gallery');
            const west = (south,north) => {
                const fixtures = lamps.filter(l => -l.position[2] > south && -l.position[2] < north);
                const lights = [...sharedLights.filter(id => id !== work.id), ...fixtures.map(l => l.id)];
                if (lights.length > 4) throw Error('West gallery light budget exceeded');
                return { ...base, name: 'G-West-'+south, geometry: [], lights,
                    position: [15,0,-(south+north)/2], bounds:[boundsFor([12,18,south,north],parts[0].height)] };
            };
            return [{ ...base, lights: sharedLights, bounds: [boundsFor([18,27,21,38],parts[0].height)] },
                west(21,32), west(32,38)];
        }
        return (locals.length ? locals : [null]).map((light, slot) => {
            const lights = light ? [...sharedLights, light.id] : [...sharedLights, ...lamps.map(l => l.id)];
            if (lights.length > 4 || monitors.length > 2) throw Error(`Slot budget exceeded in ${region.name}`);
            const midpoint = (a, b) => (a.position[0] + b.position[0]) / 2;
            const left = slot > 0 ? midpoint(locals[slot - 1], light) : -Infinity;
            const right = slot + 1 < locals.length ? midpoint(light, locals[slot + 1]) : Infinity;
            if (light && locals.length > 1) {
                // A cone whose axis has no X component has this maximum sideways reach.
                const reach = light.range * Math.sin(light.outerAngle * Math.PI / 180);
                if (light.direction[0] !== 0 || light.position[0] - reach < left ||
                    light.position[0] + reach > right) throw Error(`Light ${light.id} crosses its slot boundary`);
            }
            const bounds = floors.flatMap(({ rect: [x0,x1,n0,n1], height }) => {
                const min = Math.max(x0, left), max = Math.min(x1, right);
                return min < max ? [boundsFor([min,max,n0,n1], height)] : [];
            });
            return slot ? { ...base, name: `${region.name}-Lamp-${light.id}`,
                position: [light.position[0], 0, base.position[2]], geometry: [], bounds, lights } :
                { ...base, bounds, lights };
        });
    }).concat(transitions),
};
const playJson = `${JSON.stringify({ levels: { 'museum-v2-play': playable } }, null, 2)}\n`;
if (process.argv[2] === '--check' && process.argv.length === 3) {
    for (const [file,obj] of regionalFiles)
        if (fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n') !== obj) throw Error('Regenerate '+file);
    if (fs.readFileSync(trimFile,'utf8').replace(/\r\n/g,'\n') !== trim.obj) throw Error('Regenerate gallery-trim.obj');
    if (fs.readFileSync(portalFile,'utf8').replace(/\r\n/g,'\n') !== portal.obj) throw Error('Regenerate moon-portal.obj');
    if (fs.readFileSync(output, 'utf8').replace(/\r\n/g, '\n') !== json) throw Error('Regenerate museum-v2.json');
    if (fs.readFileSync(playOutput, 'utf8').replace(/\r\n/g, '\n') !== playJson) throw Error('Regenerate museum-v2-play.json');
} else if (process.argv.length === 2) {
    for (const [file,obj] of regionalFiles) fs.writeFileSync(file,obj);
    fs.writeFileSync(trimFile, trim.obj);
    fs.writeFileSync(portalFile, portal.obj);
    fs.writeFileSync(output, json);
    fs.writeFileSync(playOutput, playJson);
} else {
    throw Error('Usage: node tools/author-level-v2.js [--check]');
}
for (const region of regions) {
    const sizes = region.floor.map(([x0, x1, n0, n1]) => `${round(x1 - x0)} x ${round(n1 - n0)}`).join(' + ');
    console.log(`${region.name}: ${sizes} m, ${region.height} m high`);
}
for (const [name, data] of [['Graybox', level], ['Playable', playable]]) {
    console.log(`${name}: ${data.entities.length} entities, ${data.entities.filter(entity => entity.collision !== 'none').length} collision boxes`);
}
