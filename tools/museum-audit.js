// Node.js standard library only. Run from any directory.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const zlib = require('node:zlib');

const root = path.resolve(__dirname, '..');
const resolve = (...parts) => path.join(root, ...parts);
const read = (...parts) => fs.readFileSync(resolve(...parts), 'utf8');
const museum = JSON.parse(read('tests', 'fixtures', 'legacy.json')).levels;
const entities = museum.museum.entities;
const byId = new Map(entities.map(entity => [entity.id, entity]));
const round = value => Number(value.toFixed(3));

function counts(values) {
    const total = {};
    for (const value of values) total[value] = (total[value] ?? 0) + 1;
    return total;
}

function region({position: [x, , z]}) {
    if (x > 7.8) return z < -7.8 ? 'overlook' : 'workshop';
    if (z < -7.8) return 'loading';
    if (z > 6.8) return 'courtyard';
    return z > 1.5 ? 'reception' : 'gallery';
}

function edge(id, axis, side) {
    const entity = byId.get(id);
    if (entity.yaw) throw new Error(`ID ${id} is rotated. Axis-aligned edge is invalid.`);
    return entity.position[axis] + side * entity.halfSize[axis];
}

function extent(id, axis) {
    return round(edge(id, axis, 1) - edge(id, axis, -1));
}

function gap(a, b, axis) {
    return round(edge(b, axis, -1) - edge(a, axis, 1));
}

function generatedAssets() {
    const files = new Map();
    const filename = resolve('tools', 'author-museum-assets.js');
    vm.runInNewContext(read('tools', 'author-museum-assets.js'), {
        __dirname, Buffer, console,
        require(name) {
            if (name === 'node:path') return path;
            if (name === 'node:fs') return {
                mkdirSync() {},
                writeFileSync(file, data) { files.set(file, Buffer.from(data)); },
            };
            throw new Error(`Unexpected generator dependency: ${name}`);
        },
    }, {filename});
    return files;
}

function references(type) {
    return Object.fromEntries(Object.entries(museum).map(([name, area]) => [
        name, counts(area.entities.map(entity => entity[type] ?? (type === 'mesh' ? 'box' : 'graybox'))),
    ]));
}

function inventory() {
    const levelMeshes = references('mesh');
    const levelMaterials = references('material');
    const kinds = read('src', 'scene', 'Appearance.hpp');
    const renderer = read('src', 'render', 'Renderer.cpp');
    const motion = read('src', 'scene', 'CharacterMotion.cpp');
    const runtimeRefs = (kind, name) => {
        // Counts enum mentions in the renderer and character generator. These are
        // source occurrences, not per-frame mesh draws or effective instances.
        const enumNames = kinds.match(new RegExp(`enum class ${kind} \\{([^}]+)\\}`))[1]
            .split(',').map(s => s.trim());
        const array = kind === 'MeshKind' ? 'meshNames' : 'materialNames';
        const names = [...kinds.match(new RegExp(`${array}\\{([^}]+)\\}`))[1].matchAll(/"([^"]+)"/g)];
        const enumName = enumNames[names.findIndex(match => match[1] === name)];
        if (!enumName) return 0;
        const regex = new RegExp(`\\b${kind}::${enumName}\\b`, 'g');
        return [...renderer.matchAll(regex), ...motion.matchAll(regex)].length;
    };
    const levelRefs = (lookup, name) =>
        Object.fromEntries(Object.entries(lookup).map(([area, areaCounts]) => [area, areaCounts[name] ?? 0]));

    const meshes = [{name: 'box', source: 'Renderer.cpp', objFaces: null, triangles: 12,
        instances: levelRefs(levelMeshes, 'box'), codeRefs: runtimeRefs('MeshKind', 'box')}];
    const textures = [];
    const audio = [];
    for (const [file, generated] of generatedAssets()) {
        const name = path.basename(file, path.extname(file));
        const stored = fs.readFileSync(file);
        const matchesGenerator = stored.equals(generated);
        if (file.endsWith('.obj')) {
            const faces = stored.toString().split(/\r?\n/).filter(line => /^f\s/.test(line));
            meshes.push({name, objFaces: faces.length,
                triangles: faces.reduce((sum, face) => sum + face.trim().split(/\s+/).length - 3, 0),
                instances: levelRefs(levelMeshes, name), codeRefs: runtimeRefs('MeshKind', name), matchesGenerator});
        } else if (file.endsWith('.tga')) {
            textures.push({name, size: [stored.readUInt16LE(12), stored.readUInt16LE(14)],
                bpp: stored[16], matchesGenerator});
        } else {
            audio.push({name, matchesGenerator});
        }
    }
    const materialData = [...kinds.match(/materialNames\{([^}]+)\}/)[1].matchAll(/"([^"]+)"/g)];
    const scales = [...read('src', 'render', 'ArtAssets.cpp').match(/surfaces\[\] = \{([^}]+\}[\s\S]*?)\n\};/)[1]
        .matchAll(/\{[\d.f]+,\s*[\d.f]+,\s*([\d.]+)f,/g)].map(match => Number(match[1]));
    const materials = materialData.map(([, name], index) => {
        const albedo = name === 'satin-brass' ? 'brass' : name;
        const printed = name === 'exhibit-label' || name === 'freight-label';
        const texture = textures.find(entry => entry.name === albedo);
        const normal = (printed ? 'amber' : albedo) + '-normal';
        return {name, albedo: texture?.name ?? null, normal: texture ? normal : null,
            size: texture?.size ?? null, repeatPerMeter: texture && !printed ? scales[index] : null,
            texelsPerMeter: texture && !printed ? round(texture.size[0] * scales[index]) : null,
            instances: levelRefs(levelMaterials, name), codeRefs: runtimeRefs('MaterialKind', name)};
    });
    const regions = {};
    for (const name of ['courtyard', 'reception', 'gallery', 'workshop', 'overlook', 'loading']) {
        const members = entities.filter(entity => region(entity) === name);
        regions[name] = {entities: members.length, visualOnly: members.filter(e => e.visualOnly).length,
            collision: counts(members.map(e => e.collision)), meshes: counts(members.map(e => e.mesh ?? 'box'))};
    }
    return {map: {
        courtyard: {nominal: [extent(34, 0), round(byId.get(34).position[2] - byId.get(29).position[2])],
            inner: [gap(32, 33, 0), gap(29, 34, 2)], wall: extent(34, 1), opening: gap(887, 888, 0)},
        reception: {nominal: [round(byId.get(26).position[0] - byId.get(25).position[0]),
            round(byId.get(29).position[2] - byId.get(23).position[2])],
            inner: [gap(25, 26, 0), gap(23, 29, 2)], ceiling: edge(400, 1, -1),
            galleryOpening: gap(301, 24, 0), staffOpening: gap(360, 361, 2)},
        gallery: {nominal: [round(byId.get(306).position[0] - byId.get(20).position[0]),
            round(byId.get(23).position[2] - byId.get(50).position[2])],
            inner: [gap(20, 306, 0), gap(50, 23, 2)], ceiling: edge(828, 1, -1), opening: gap(50, 51, 0)},
        workshop: {nominal: [extent(313, 0), extent(313, 2)], inner: [gap(306, 661, 0), gap(316, 314, 2)],
            ceiling: edge(740, 1, -1)},
        loading: {nominal: [extent(52, 0), round(byId.get(50).position[2] - byId.get(52).position[2])],
            inner: [gap(20, 312, 0), gap(52, 50, 2)], ceiling: edge(757, 1, -1)},
    }, entities: entities.length, visualOnly: entities.filter(e => e.visualOnly).length,
    collision: counts(entities.map(e => e.collision)), regions, levelMeshes, levelMaterials, meshes, textures, materials, audio};
}

const width = 1920, height = 1080;
const crcTable = Array.from({length: 256}, (_, byte) => {
    for (let bit = 0; bit < 8; bit += 1) byte = (byte >>> 1) ^ ((byte & 1) ? 0xedb88320 : 0);
    return byte;
});
function pngChunk(type, data) {
    const name = Buffer.from(type);
    let crc = 0xffffffff;
    for (const bytes of [name, data]) {
        for (const byte of bytes) crc = (crc >>> 8) ^ crcTable[(crc ^ byte) & 255];
    }
    const length = Buffer.alloc(4), checksum = Buffer.alloc(4);
    length.writeUInt32BE(data.length);
    checksum.writeUInt32BE((crc ^ 0xffffffff) >>> 0);
    return Buffer.concat([length, name, data, checksum]);
}

function savePng(file, rgb, width = 1920, height = 1080) {
    const header = Buffer.alloc(13);
    header.writeUInt32BE(width);
    header.writeUInt32BE(height, 4);
    header[8] = 8;
    header[9] = 2;
    const rows = Buffer.alloc(height * (width * 3 + 1));
    // Sub filter, one byte per RGB channel. Modulo arithmetic is applied on write.
    for (let y = 0; y < height; ++y) {
        const start = y * width * 3;
        rows[start + y] = 1;
        for (let x = 0; x < width * 3; ++x) {
            rows[start + y + x + 1] = rgb[start + x] - (x >= 3 ? rgb[start + x - 3] : 0);
        }
    }
    fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
        pngChunk('IHDR', header), pngChunk('IDAT', zlib.deflateSync(rows)), pngChunk('IEND', Buffer.alloc(0))]));
}

function readFrame(directory, name) {
    const data = fs.readFileSync(path.join(directory, name + '.bgra'));
    if (data.length !== width * height * 4) throw new Error(`Unexpected framebuffer size: ${name}`);
    const rgb = Buffer.alloc(width * height * 3);
    for (let y = 0; y < height; ++y) {
        for (let x = 0; x < width; ++x) {
            const source = ((height - 1 - y) * width + x) * 4;
            const destination = (y * width + x) * 3;
            rgb[destination] = data[source + 2];
            rgb[destination + 1] = data[source + 1];
            rgb[destination + 2] = data[source];
        }
    }
    return rgb;
}

const luma = (rgb, i) => 0.2126 * rgb[i] + 0.7152 * rgb[i + 1] + 0.0722 * rgb[i + 2];
function effect(scene, off) {
    let total = 0, changed = 0;
    for (let i = 0; i < scene.length; i += 3) {
        const delta = Math.abs(luma(scene, i) - luma(off, i));
        total += delta;
        if (delta >= 2) ++changed;
    }
    return {meanDeltaLuma8: round(total / (width * height)), pixelsDeltaAtLeast2Pct: round(100 * changed / (width * height))};
}

function summarize(scene, noPlayer) {
    const hue = Array(12).fill(0), saturation = Array(5).fill(0), value = Array(5).fill(0);
    let sumS = 0, sumV = 0, foreground = 0, contrast = 0, weakContrast = 0;
    let minX = width, minY = height, maxX = 0, maxY = 0;
    for (let i = 0; i < scene.length; i += 3) {
        const [r, g, b] = [scene[i], scene[i + 1], scene[i + 2]];
        const high = Math.max(r, g, b), spread = high - Math.min(r, g, b);
        const s = high === 0 ? 0 : spread / high;
        const v = high / 255;
        sumS += s;
        sumV += v;
        ++saturation[Math.min(4, Math.floor(s * 5))];
        ++value[Math.min(4, Math.floor(v * 5))];
        if (s >= 0.1 && high >= 13) {
            const sector = high === r ? (g - b) / spread : high === g ? 2 + (b - r) / spread : 4 + (r - g) / spread;
            ++hue[Math.floor(((sector + 6) % 6) * 2)];
        }
        if (Math.max(Math.abs(r - noPlayer[i]), Math.abs(g - noPlayer[i + 1]), Math.abs(b - noPlayer[i + 2])) >= 8) {
            const pixel = i / 3, x = pixel % width, y = Math.floor(pixel / width);
            minX = Math.min(minX, x);
            minY = Math.min(minY, y);
            maxX = Math.max(maxX, x);
            maxY = Math.max(maxY, y);
            ++foreground;
            const delta = Math.abs(luma(scene, i) - luma(noPlayer, i));
            contrast += delta;
            if (delta < 16) ++weakContrast;
        }
    }
    const pct = histogram => histogram.map(bin => round(100 * bin / (width * height)));
    return {dominantHueStart: 30 * hue.indexOf(Math.max(...hue)), huePct: pct(hue),
        meanS: round(sumS / (width * height)), meanV: round(sumV / (width * height)),
        saturationPct: pct(saturation), valuePct: pct(value),
        changedPixels: foreground, contrastMean8: foreground ? round(contrast / foreground) : null,
        lowLumaContrastPct: foreground ? round(100 * weakContrast / foreground) : null,
        playerBounds: foreground ? [minX, minY, maxX, maxY] : null};
}

const linearChannel = Array.from({length: 256}, (_, i) => {
    const v = i / 255;
    return v <= 0.04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4;
});
function lab(r, g, b) {
    const f = t => t > .008856 ? Math.cbrt(t) : 7.787 * t + 16 / 116;
    const x = f((.4124564 * r + .3575761 * g + .1804375 * b) / .95047);
    const y = f(.2126729 * r + .7151522 * g + .0721750 * b);
    const z = f((.0193339 * r + .1191920 * g + .9503041 * b) / 1.08883);
    return [116 * y - 16, 500 * (x - y), 200 * (y - z)];
}

function actorContrast(scene, hidden) {
    const differences = [];
    for (let i = 0; i < scene.length; i += 3) {
        if (Math.max(Math.abs(scene[i] - hidden[i]), Math.abs(scene[i + 1] - hidden[i + 1]),
            Math.abs(scene[i + 2] - hidden[i + 2])) < 8) continue;
        const a = lab(linearChannel[scene[i]], linearChannel[scene[i + 1]], linearChannel[scene[i + 2]]);
        const b = lab(linearChannel[hidden[i]], linearChannel[hidden[i + 1]], linearChannel[hidden[i + 2]]);
        differences.push(Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
    }
    differences.sort((a, b) => a - b);
    const at = p => differences.length ? round(differences[Math.floor(p * (differences.length - 1))]) : null;
    return {pixels: differences.length, deltaE10: at(.1), deltaE50: at(.5)};
}

function meanHue(scene) {
    let cos = 0, sin = 0;
    for (let i = 0; i < scene.length; i += 3) {
        const r = scene[i], g = scene[i + 1], b = scene[i + 2];
        const high = Math.max(r, g, b), spread = high - Math.min(r, g, b);
        if (high < 13 || spread / high < .1) continue;
        const sector = high === r ? (g - b) / spread : high === g ? 2 + (b - r) / spread : 4 + (r - g) / spread;
        cos += Math.cos(sector * Math.PI / 3);
        sin += Math.sin(sector * Math.PI / 3);
    }
    return round((Math.atan2(sin, cos) * 180 / Math.PI + 360) % 360);
}

function lookShots(input, output) {
    fs.mkdirSync(output, {recursive: true});
    const result = {};
    const frames = fs.readdirSync(input).filter(file => /^(before|after)_0[1-6]-[a-z-]+\.bgra$/.test(file) &&
        !/-no-(player|guards|volume)\.bgra$/.test(file)).sort();
    if (frames.length !== 12) throw Error('Expected six P3 camera pairs');
    for (const file of frames) {
        const name = file.slice(0, -5);
        const scene = readFrame(input, name);
        const hidden = readFrame(input, name + '-no-player');
        const data = summarize(scene, hidden);
        result[name] = {meanH: meanHue(scene), meanS: data.meanS, meanV: data.meanV,
            hue180to210Pct: data.huePct[6], playerLowLumaContrastPct: data.lowLumaContrastPct,
            player: actorContrast(scene, hidden), guards: actorContrast(scene, readFrame(input, name + '-no-guards')),
            volume: effect(scene, readFrame(input, name + '-no-volume'))};
        savePng(path.join(output, name + '.png'), scene);
    }
    fs.writeFileSync(path.join(output, 'look-metrics.json'), JSON.stringify(result, null, 2) + '\n');
}

function shots(input, output) {
    const destination = path.join(output, 'shots', 'P0');
    fs.mkdirSync(destination, {recursive: true});
    const data = {};
    const frames = fs.readdirSync(input).filter(file => file.endsWith('-baseline.bgra')).sort();
    if (frames.length !== 6) throw new Error('Expected six fixed camera baselines');
    for (const frame of frames) {
        const name = frame.replace('-baseline.bgra', '');
        const scene = readFrame(input, name + '-scene');
        data[name] = {...summarize(scene, readFrame(input, name + '-no-player')),
            bloom: effect(scene, readFrame(input, name + '-no-bloom')),
            volumetric: effect(scene, readFrame(input, name + '-no-volume'))};
        savePng(path.join(destination, 'before_' + name + '.png'), readFrame(input, name + '-baseline'));
    }
    const stride = path.join(input, '01-courtyard-stride.bgra');
    if (fs.existsSync(stride)) {
        savePng(path.join(destination, 'detail_01-rest.png'), readFrame(input, '01-courtyard-scene'));
        savePng(path.join(destination, 'detail_01-stride.png'), readFrame(input, '01-courtyard-stride'));
    }
    fs.copyFileSync(path.join(input, 'hud.csv'), path.join(output, 'hud.csv'));
    fs.writeFileSync(path.join(output, 'shots-metrics.json'), JSON.stringify(data, null, 2) + '\n');
}

function sampleStats(values) {
    const sorted = values.slice().sort((a, b) => a - b);
    const middle = Math.floor(sorted.length / 2);
    return {min: round(sorted[0]), median: round(sorted.length % 2 ? sorted[middle] :
        (sorted[middle - 1] + sorted[middle]) / 2),
    p95: round(sorted[Math.ceil(sorted.length * 0.95) - 1]), max: round(sorted.at(-1))};
}

function grayboxStats(input, output) {
    const [, ...lines] = fs.readFileSync(path.join(input, 'v2-benchmark.csv'), 'utf8').trim().split(/\r?\n/);
    const rows = lines.map(line => line.split(',').map(Number));
    const stats = samples => ({frames: samples.length, frameMs: sampleStats(samples.map(row => row[10])),
        sceneDraws: sampleStats(samples.map(row => row[7])), allDraws: sampleStats(samples.map(row => row[8])),
        shadowUpdates: Math.max(...samples.map(row => row[9]))});
    const results = [];
    for (const cull of [1, 0]) {
        for (const run of [1, 2, 3]) {
            const samples = rows.filter(row => row[0] === cull && row[1] === run);
            if (!samples.length || samples.at(-1)[2] !== 8) throw Error('Incomplete graybox benchmark');
            const sections = Array.from({length: 8}, (_, index) => {
                const section = samples.filter(row => row[2] === index + 1);
                if (!section.length) throw Error(`Missing graybox segment ${index + 1}`);
                return {section: `D${index}-D${index + 1}`, ...stats(section)};
            });
            results.push({cull: Boolean(cull), run, meters: samples.at(-1)[6], ...stats(samples), sections});
        }
    }
    const summary = path.join(output, 'v2-performance.json');
    fs.writeFileSync(summary, JSON.stringify(results, null, 2) + '\n');
    for (const run of results) {
        console.log(`Cull ${run.cull}, run ${run.run}: ${run.frameMs.median}/${run.frameMs.p95} ms median/P95, ${run.sceneDraws.median}/${run.sceneDraws.p95} scene draws`);
    }
    if (results.some(run => run.cull && (run.frameMs.p95 > 4.5 || run.sections.some(section => section.frameMs.p95 > 4.5)))) {
        throw Error('Graybox performance exceeded 4.5 ms P95');
    }
}

function replayStats(file) {
    const [header, ...lines] = fs.readFileSync(file, 'utf8').trim().split(/\r?\n/);
    const fields = header.split(',');
    const rows = lines.map(line => Object.fromEntries(line.split(',').map((v, i) =>
        [fields[i], fields[i] === 'section' ? v : Number(v)])));
    if (!rows.length || rows.at(-1).state !== 4) throw new Error('Replay did not escape');
    const time = ticks => round(ticks / 60);
    const distance = samples => round(samples.reduce((sum, row) => sum + row.moved_m, 0));
    const walk = rows.filter(row => !row.held && row.moved_m >= 0.0001);
    const drag = rows.filter(row => row.held && row.moved_m >= 0.0001);
    const stats = sampleStats;
    const sections = [...new Set(rows.map(row => row.section))].map(section => {
        const matches = rows.filter(row => row.section === section);
        const last = matches.at(-1);
        const threats = Object.fromEntries(fields.filter(field => /^(guard|monitor)_/.test(field))
            .map(field => [field, round(Math.max(...matches.map(row => row[field])))]));
        return {section, fromTick: matches[0].tick, toTick: last.tick,
            meters: distance(matches), seconds: time(matches.length), x: last.x, z: last.z, threats};
    });
    const perf = rows[0].frame_ms > 0 ? {
        frames: rows.length, frameMs: stats(rows.map(row => row.frame_ms)),
        sceneDraws: stats(rows.map(row => row.scene_draws)), allDraws: stats(rows.map(row => row.all_draws)),
        shadowMainMs: stats(rows.map(row => row.shadow_main_ms)), shadowArtMs: stats(rows.map(row => row.shadow_art_ms)),
        shadowTotalMs: stats(rows.map(row => row.shadow_main_ms + row.shadow_art_ms)),
        shadowUpdated: stats(rows.map(row => row.shadow_updated)), shadowReused: stats(rows.map(row => row.shadow_reused)),
    } : null;
    return {meters: rows.at(-1).distance_m, seconds: time(rows.length), walkMeters: distance(walk),
        walkSeconds: time(walk.length), dragMeters: distance(drag), dragSeconds: time(drag.length),
        stationarySeconds: time(rows.length - walk.length - drag.length), peakAlert: rows.at(-1).peak_alert,
        sections, perf};
}

const [mode = 'inventory', input, output] = process.argv.slice(2);
if (mode === 'inventory') process.stdout.write(JSON.stringify(inventory(), null, 2) + '\n');
else if (mode === 'shots' && input && output) shots(input, output);
else if (mode === 'v2-look-shots' && input && output) lookShots(input, output);
else if (mode === 'v2-interior-shots') {
    const phase = process.argv[5];
    if (!['before','after'].includes(phase)) throw Error('Use -Candidate before or after');
    const on = readFrame(input,'sconce'), off = readFrame(input,'sconce-off');
    let changed = 0;
    for (let i = 0; i < on.length; i += 3)
        if (on[i] - off[i] >= 4) ++changed;
    if (changed < 1000 || !on.equals(readFrame(input,'sconce-restored')))
        throw Error('K comparison failed: ' + changed + ' warmer pixels or non-identical restore');
    console.log('K comparison: ' + changed + ' brighter red pixels, identical restore');
    savePng(path.join(output,'before_k.png'),off);
    savePng(path.join(output,'after_k.png'),on);
    for (const view of ['court','garden','porch_sign','foyer_sign','foyer_art','tools','studio_sign','study','west_art','west_window','hall_sign','hall_art','dock_sign','exit_sign','dock_art',
        'sconce','aisle','north','brass','south','column','west','desk','east','walk','foyer','porch','studio','case','freight'])
        savePng(path.join(output,phase+'_'+view+'.png'),readFrame(input,view));
}
else if (mode === 'v2-reflection-shots') {
    const rows = fs.readFileSync(path.join(input,'reflection.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>l.split(','));
    const results = [];
    fs.mkdirSync(output,{recursive:true});
    for (const view of ['walk','w8','foyer','porch','studio','case','control','freight','floor','door']) {
        const times = rows.filter(r=>r[0]===view);
        if (times.length !== 30 || times.some(r=>!(+r[1]>0 && +r[2]>0))) throw Error('Missing timings: '+view);
        const [before,after] = ['before','after'].map(phase=>{
            const name = phase+'_'+view;
            const rgb = readFrame(input,name);
            savePng(path.join(output,name+'.png'),rgb);
            return rgb;
        });
        let changed=0, peak=0;
        for (let i=0; i<before.length; i+=3) {
            const delta=(after[i]-before[i]+2*(after[i+1]-before[i+1])+after[i+2]-before[i+2])/4;
            if (delta>=4) ++changed;
            peak=Math.max(peak,delta);
        }
        const off=sampleStats(times.map(r=>+r[1])), on=sampleStats(times.map(r=>+r[2]));
        const deltaMs=sampleStats(times.map(r=>r[2]-r[1])).median;
        console.log(view,changed,peak,deltaMs.toFixed(3));
        results.push({view,changed,peak,off,on,deltaMs});
    }
    fs.writeFileSync(path.join(output,'reflection.json'),JSON.stringify(results,null,2)+'\n');
    if (results.some(r=>!r.changed)) throw Error('Missing visible reflection response');
}
else if (mode === 'v2-ao-shots') {
    const rows=fs.readFileSync(path.join(input,'ao.csv'),'utf8').trim().split(/\r?\n/).slice(1).map(l=>l.split(','));
    const results=[];
    for (const view of ['walk','foyer-side','studio','case','control','freight','corner','bench']) {
        const times=rows.filter(r=>r[0]===view).map(r=>Number(r[2]));
        if(times.length!==30 || times.some(t=>!(t>0))) throw Error('Incomplete GPU timing for '+view);
        const [a,b]=['before','after'].map(phase=>{
            const name=phase+'_'+view;
            const rgb=readFrame(input,name);
            savePng(path.join(output,name+'.png'),rgb);
            return rgb;
        });
        let darkened=0, lifted=0, peak=0, sum=0;
        for(let i=0;i<a.length;i+=3) {
            const delta=(a[i]-b[i]+2*(a[i+1]-b[i+1])+a[i+2]-b[i+2])/4;
            if(delta>=4) darkened++;
            if(delta<=-4) lifted++;
            peak=Math.max(peak,delta);
            sum+=delta;
        }
        if(!darkened || lifted) throw Error('Unexpected AO response at '+view+': '+darkened+' dark, '+lifted+' bright');
        const gpu=sampleStats(times);
        console.log(view,gpu.median,gpu.p95,darkened,peak);
        results.push({view,gpuMs:gpu,darkened,lifted,peak,meanDrop:sum/(width*height)});
    }
    fs.writeFileSync(path.join(output,'ao.json'),JSON.stringify(results,null,2)+'\n');
}
else if (mode === 'v2-wood-shots') {
    const phase = process.argv[5] || 'after';
    if (!['before','after'].includes(phase)) throw Error('Use -Candidate before or after');
    const frames = [0,64,127].map(cm=>{
        const rgb=readFrame(input,'wood-'+cm);
        savePng(path.join(output,phase+'_wood-'+cm+'.png'),rgb);
        return rgb;
    });
    // Compare local contrast, not absolute brightness, as the cover moves under a light.
    for (const frame of frames.slice(1)) {
        let aa=0,bb=0,ab=0;
        for (let y=340;y<740;y++) for (let x=520;x<1400;x++) {
            const i=(y*width+x)*3+1;
            const a=frames[0][i]-frames[0][i+width*3*5];
            const b=frame[i]-frame[i+width*3*5];
            aa+=a*a; bb+=b*b; ab+=a*b;
        }
        const correlation=ab/Math.sqrt(aa*bb);
        console.log(phase,'grain correlation',correlation);
        if (phase==='after' && !(correlation>.95)) throw Error('Wood slid relative to the moving cover');
    }
}
else if (mode === 'v2-motion') {
    const phase = process.argv[5];
    if (!['before','after'].includes(phase)) throw Error('Use -Candidate before or after');
    for (const name of ['standing','stride','crouched','guard-shadow','hidden','near'])
        savePng(path.join(output,phase+'_'+name+'.png'),readFrame(input,name));
    if (phase === 'after') {
        const rest = readFrame(input,'hidden');
        const step = readFrame(input,'hidden-step');
        const restored = readFrame(input,'hidden-rest');
        let changed = 0;
        for (let i=0; i<rest.length; i+=3)
            if (Math.abs(rest[i+1]-step[i+1]) > 12) ++changed;
        console.log('Hidden actor shadow changed pixels:',changed,'restored:',rest.equals(restored));
        if (changed < 500 || !rest.equals(restored)) throw Error('Frozen pose shadow or stale depth');
    }
    for (const clip of ['walk','run','crouch','push','caught','guard','sneak','throw','back','press','collect','idle','panel']) {
        const w = clip === 'panel' ? 960 : ['push','press','collect','throw'].includes(clip) ? 500 : 340, h = clip === 'panel' ? 540 : 480, strip = Buffer.alloc(w*h*3*5);
        for (let i=0;i<5;i++) {
            const frame = readFrame(input, clip+i);
            for (let y=0;y<h;y++) for (let x=0;x<w;x++) {
                const p = ((height/2-h+y*2)*width+width/2-w+x*2)*3;
                for (let c=0;c<3;c++) strip[((y*5+i)*w+x)*3+c] =
                    (frame[p+c]+frame[p+c+3]+frame[p+c+width*3]+frame[p+c+width*3+3])/4;
            }
        }
        savePng(path.join(output,phase+'_'+clip+'.png'),strip,w*5,h);
    }
}
else if (mode === 'v2-fountain-shots' && input && output) {
    const rows = ['before_fountain-entry', 'after_fountain-entry', 'before_fountain-close', 'after_fountain-close',
        'fountain-motion-a', 'fountain-motion-b', 'fountain-paused-a', 'fountain-paused-b'];
    for (let angle = 1; angle <= 8; angle++) rows.push(`fountain-side-${angle}`);
    const frames = new Map(rows.map(name => [name, readFrame(input, name)]));
    const difference = (before, after) => {
        const a = frames.get(before), b = frames.get(after);
        let count = 0;
        for (let y = height/2-175; y < height/2+175; y++) {
            for (let x = width/2-230; x < width/2+230; x++) {
                const k = (y*width+x)*3;
                const delta = Math.max(Math.abs(a[k]-b[k]), Math.abs(a[k+1]-b[k+1]), Math.abs(a[k+2]-b[k+2]));
                if (delta > 5) count++;
            }
        }
        return count;
    };
    const moving = difference('fountain-motion-a', 'fountain-motion-b');
    const paused = difference('fountain-paused-a', 'fountain-paused-b');
    if (moving < 150 || paused !== 0) throw Error(`Fountain animation pixels: moving=${moving} paused=${paused}`);
    for (const [name,frame] of frames) savePng(path.join(output, name+'.png'), frame);
    console.log(`Changed pixels in the fountain crop: moving=${moving}, paused=${paused}`);
}
else if (['v2-gallery-shots', 'v2-rollout-shots', 'v2-portal-shots', 'v2-lawn-shots', 'v2-lantern-shots'].includes(mode) && input && output) {
    const views = {
        'v2-gallery-shots': ['gallery-floor', 'gallery-wall', 'gallery-raking', 'gallery-entry', 'gallery-turn', 'gallery-corner', 'gallery-inlay'],
        'v2-rollout-shots': ["approach","facade","wing","walk","pool","post","garden","foyer","foyer-side","porch","studio","workbench","control","case","exhibit","freight","rack","w8","garden-path","apron","return"],
        'v2-portal-shots': ['approach','portal','inside','threshold'],
        'v2-lawn-shots': ['lawn-entry', 'lawn-edge', 'lawn-garden'],
        'v2-lantern-shots': ['lantern-pool-1', 'lantern-pool-2', 'lantern-pool-3', 'lantern-pool-4',
            'lantern-seam', 'lantern-window'],
    }[mode];
    for (const view of views) {
        for (const phase of ['before', 'after']) {
            const name = `${phase}_${view}`;
            savePng(path.join(output, `${name}.png`), readFrame(input, name));
        }
    }
    if (mode === 'v2-lawn-shots' && process.argv[5] === 'M30b') {
        const [still, moved, repeated] = [0,1,2].map(i=>fs.readFileSync(path.join(input,'wind-'+i+'.bgra')));
        if (!moved.equals(repeated)) throw Error('Grass changed at identical simulation time');
        let pixels=0;
        for(let i=0;i<still.length;i+=4) if(Math.abs(still[i+1]-moved[i+1])>3) pixels++;
        if(pixels<50) throw Error('No visible blade motion');
        console.log('Grass wind: '+pixels+' pixels changed, repeated time identical');
    }
    if (mode === 'v2-lantern-shots') {
        const csv = fs.readFileSync(path.join(input, 'courtyard-light.csv'), 'utf8');
        const rows = new Map(csv.trim().split(/\r?\n/).slice(1).map(line => {
            const [revision, point, ...values] = line.split(',');
            return [`${revision}/${point}`, values.map(Number)];
        }));
        const expectedIds = {
            'pool-1': 312, 'pool-2': 313, 'pool-3': 314, 'pool-4': 315,
            'outside-pool': 312, patrol: 314, 'gate-window': 315, seam: 0, garden: 0,
        };
        for (const [point, expectedId] of Object.entries(expectedIds)) {
            const [, beforeLamp, beforeCpu, beforeGpu, , beforeAlert] = rows.get(`before/${point}`);
            const [slots, lamp, cpu, gpu, error, alert] = rows.get(`after/${point}`);
            if (process.argv[5] === 'M30b' && rows.get('before/'+point).some((v,i)=>
                Math.abs(v-rows.get('after/'+point)[i])>.00001))
                throw Error('Surface detail changed exposure or patrol at '+point);
            if (slots !== 4 || lamp !== expectedId || error >= .06) throw Error(`Lantern regression at ${point}`);
            if (point.startsWith('pool-') && beforeLamp !== lamp &&
                Math.min(cpu - beforeCpu, gpu - beforeGpu) < .25) throw Error(`Lamp did not light ${point}`);
            if (['gate-window', 'seam', 'garden'].includes(point) &&
                (Math.max(Math.abs(cpu - beforeCpu), Math.abs(gpu - beforeGpu)) > .005 ||
                 Math.abs(alert - beforeAlert) > .001)) throw Error(`Lantern changed ${point}`);
        }
        const averageFloor = (phase, i) => {
            const rgb = readFrame(input, `${phase}_lantern-pool-${i}`);
            let sum = 0;
            for (let y = height / 2 - 24; y < height / 2 + 24; y++) {
                for (let x = width / 2 - 24; x < width / 2 + 24; x++) {
                    const i = (y * width + x) * 3;
                    sum += .2126 * rgb[i] + .7152 * rgb[i + 1] + .0722 * rgb[i + 2];
                }
            }
            return sum / (48 * 48);
        };
        for (let i = 1; i <= 4; i++) {
            const before = averageFloor('before', i), after = averageFloor('after', i);
            const [ , originalLamp] = rows.get(`before/pool-${i}`);
            if (originalLamp !== 311+i && after - before < 8) throw Error(`Lantern ${i} did not brighten the stone`);
            console.log(`Lantern ${i} ground brightness: ${before.toFixed(1)} -> ${after.toFixed(1)} out of 255`);
        }
        fs.writeFileSync(path.join(output, 'courtyard-light.csv'), csv);
    }
}
else if (mode === 'v2-shots' && input && output) {
    for (const view of ['overview', 'courtyard_overlap', 'plan']) {
        for (const phase of ['before', 'after']) {
            const name = `${phase}_${view}`;
            savePng(path.join(output, `${name}.png`), readFrame(input, name));
        }
    }
}
else if (mode === 'v2-benchmark' && input && output) grayboxStats(input, output);
else if (mode === 'v2-observation-shots' && input && output) {
    for (const name of ['before_bell_window', 'after_bell_window', 'detail_bell_turn',
        'before_console_window', 'after_console_window', 'detail_console_lifting', 'detail_console_raised',
        'case_west','case_east','case_corner','case_open','case_empty','case_closed']) {
        savePng(path.join(output, name + '.png'), readFrame(input, name));
    }
}
else if (mode === 'v2-play-shots' && input && output) {
    const views = ['gate', 'reception', 'shutdown', 'workshop', 'gallery', 'loading'];
    const names = views.flatMap(view => ['before_', 'after_'].map(prefix => prefix + view))
        .concat(['detail_shutdown_off', 'detail_gallery_lamp', 'detail_gallery_box']);
    for (const name of names) savePng(path.join(output, name + '.png'), readFrame(input, name));
}
else if (mode === 'v2-play-benchmark' && input && output) {
    const stats = rows => ({frames: rows.length, frameMs: sampleStats(rows.map(row => Number(row[4]))),
        sceneDraws: sampleStats(rows.map(row => Number(row[5]))), allDraws: sampleStats(rows.map(row => Number(row[6]))),
        ...(rows[0]?.length >= 20 ? {
            decorationDraws: sampleStats(rows.map(row => Number(row[18]))),
            decorationInstances: sampleStats(rows.map(row => Number(row[19]))),
        } : {})});
    const results = [1, 2, 3].map(run => {
        const [, ...lines] = fs.readFileSync(path.join(input, `v2-play-perf-${run}.csv`), 'utf8').trim().split(/\r?\n/);
        const rows = lines.map(line => line.split(','));
        if (rows.at(-1)?.[7] !== '4') throw Error(`Benchmark ${run} did not escape`);
        return {run, full: stats(rows), bc: stats(rows.filter(row => row[1] === 'B-C')),
            df: stats(rows.filter(row => row[1] === 'D-F'))};
    });
    fs.writeFileSync(path.join(output, 'v2-play-performance.json'), JSON.stringify(results, null, 2) + '\n');
    for (const result of results) console.log(`Run ${result.run}: P95 ${result.full.frameMs.p95} ms, B/C ${result.bc.frameMs.p95}, D/F ${result.df.frameMs.p95}`);
    if (results.some(result => [result.full, result.bc, result.df].some(group => group.frameMs.p95 > 8.3)))
        throw Error('v2 playback exceeded 8.3 ms');
}
else if (mode === 'replay' && input) process.stdout.write(JSON.stringify(replayStats(input), null, 2) + '\n');
else throw new Error('Usage: node tools/museum-audit.js inventory | shots RAW_DIR OUTPUT_DIR | v2-shots RAW_DIR OUTPUT_DIR | v2-benchmark RAW_DIR OUTPUT_DIR | replay CSV');
