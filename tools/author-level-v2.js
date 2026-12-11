const fs = require('node:fs');
const path = require('node:path');
const { regions, doors, windows, fixtures } = require('./level-v2-data');
const play = require('./level-v2-play');
const looks = require('./level-v2-look');

const output = path.join(__dirname, '../assets/levels/museum-v2.json');
const playOutput = path.join(__dirname, '../assets/levels/museum-v2-play.json');
const round = n => Number(n.toFixed(5));
const styles = {
    floor: [.52, 'opaque'], wall: [.68, 'opaque'], roof: [.63, 'opaque'],
    cover: [.43, 'opaque'], hedge: [.32, 'opaque'], glass: [.82, 'glass'],
    stripe: [.94, 'none'], door: [.36, 'opaque'],
};
function buildGeometry(regions, doors, windows, fixtures, overrides = new Map(), additions = [], stylized = false) {
    const entities = [];
    const entityIds = new Set();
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
    function edge(region, id, axis, coordinate, min, max, outside) {
        const key = `${axis}:${coordinate}`;
        if (!edges.has(key)) edges.set(key, []);
        edges.get(key).push({ region, id, axis, coordinate, min, max, outside });
    }

    for (const [index, region] of regions.entries()) {
        for (const [part, [x0, x1, n0, n1]] of region.floor.entries()) {
            box(index === 0 && part === 0 ? 1 : region.id + part, `${region.name}-floor-${part}`,
                x0, x1, n0, n1, -.25, 0, 'floor', { brightness: .50 + (index % 4) * .035 });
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
        box(id, label, ...(replacement ? [...replacement, shape[7]] : shape));
    }
    for (const fixture of additions) box(...fixture);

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
    return { level, geometryFor };
}

const { level } = buildGeometry(regions, doors, windows, fixtures);
const json = `${JSON.stringify({ levels: { 'museum-v2': level } }, null, 2)}\n`;
const playRegions = [...regions, play.observationRoom];
const { level: playLevel, geometryFor } = buildGeometry(playRegions, [...doors, play.observationDoor],
    [...windows, play.observationWindow], fixtures, play.overrides, play.geometry, true);
const connected = ['A', 'B', 'C', 'D', 'F', 'G', 'H', 'I'];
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
    const lights = [...new Set([...play.activation[first][0], ...play.activation[second][0]])];
    const monitors = [...new Set([...play.activation[first][1], ...play.activation[second][1]])];
    if (lights.length > 4 || monitors.length > 2) throw Error(`Slot budget exceeded at ${name}`);
    const direction = axis === 'N' ? [0, 0, -1] : [first === 'F' ? -1 : 1, 0, 0];
    return { name: `${first}/${second}`, position: bounds.position, yaw: 0, transition: true,
        lookTransition: { from: first, to: second, axis: direction },
        bounds: [bounds], moonBounds: moonBounds(index, index + 1), lights, monitors };
});
const playable = {
    ...playLevel, ...play.configuration,
    regions: playLevel.regions.map(region => {
        const parts = regionsAt(region.name);
        const [lights, monitors] = play.activation[region.name];
        const bounds = parts.flatMap(entry => entry.floor.map(part => boundsFor(part, entry.height)));
        const index = connected.indexOf(region.name);
        if (!looks[region.name]) throw Error(`Missing look for ${region.name}`);
        return { ...region, bounds, lights, monitors, look: looks[region.name], moonBounds: moonBounds(index, index),
            geometry: parts.flatMap(entry => geometryFor(entry.id)) };
    }).concat(transitions),
};
const playJson = `${JSON.stringify({ levels: { 'museum-v2-play': playable } }, null, 2)}\n`;
if (process.argv[2] === '--check' && process.argv.length === 3) {
    if (fs.readFileSync(output, 'utf8').replace(/\r\n/g, '\n') !== json) throw Error('Regenerate museum-v2.json');
    if (fs.readFileSync(playOutput, 'utf8').replace(/\r\n/g, '\n') !== playJson) throw Error('Regenerate museum-v2-play.json');
} else if (process.argv.length === 2) {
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
