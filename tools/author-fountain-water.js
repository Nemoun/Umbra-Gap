const fs = require('node:fs');
const path = require('node:path');

// Match the source fountain's 1.40 m by 1.08 m bounds before scene scaling.
function model(description) {
    const lines = ['# ' + description];
    const edges = new Map();
    let nextVertex = 1;
    return {
        triangle(corners, reverse = false) {
            const first = nextVertex;
            const positions = corners.map(([x,y,z]) =>
                [x/.7,2*y/1.08-1,z/.7].map(value => (Math.abs(value)<.0000005 ? 0 : value).toFixed(6)).join(' '));
            for (const [i, [, , ,u,v]] of corners.entries()) {
                lines.push('v ' + positions[i]);
                lines.push(`vt ${u.toFixed(6)} ${v.toFixed(6)}`);
                nextVertex++;
            }
            const indices = [first, first+1, first+2];
            if (reverse) indices.reverse();
            lines.push('f ' + indices.map(index => `${index}/${index}`).join(' '));
            if (reverse) positions.reverse();
            for (let i=0; i<3; i++) {
                const [a,b] = [positions[i],positions[(i+1)%3]];
                const key = a < b ? a + ' / ' + b : b + ' / ' + a;
                const edge = edges.get(key) ?? { count: 0, direction: 0 };
                edge.count++;
                edge.direction += a < b ? 1 : -1;
                edges.set(key, edge);
            }
        },
        checkClosed() {
            for (const [key, edge] of edges) {
                if (edge.count !== 2 || edge.direction !== 0) throw Error(`Unclosed stone edge: ${key}`);
            }
        },
        save(name) {
            const file = path.join(__dirname, `../assets/models/${name}.obj`);
            const contents = lines.join('\n') + '\n';
            if (process.argv.includes('--check')) {
                if (fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n') !== contents)
                    throw Error(`Regenerate ${name}.obj`);
            } else {
                fs.writeFileSync(file, contents);
            }
        },
    };
}

const water = model('Original water surface and overflow for the P4 fountain');

function basin(y, radius) {
    const ring = i => {
        const angle = i * 2*Math.PI / 32;
        const x = Math.cos(angle), z = Math.sin(angle);
        return [radius*x,y,radius*z,x,z];
    };
    for (let i=0; i<32; i++) water.triangle([[0,y,0,0,0],ring(i+1),ring(i)]);
}

function overflow(startY, endY, startR, endR, count, width, offset) {
    for (let i=0; i<count; i++) {
        const angle = (i+offset)*2*Math.PI/count;
        const edge = (t, side) => {
            const radius = startR + (endR-startR)*t*t;
            const spread = side * width * (1-.56*t);
            return [Math.cos(angle)*radius + Math.sin(angle)*spread, startY+(endY-startY)*t,
                Math.sin(angle)*radius-Math.cos(angle)*spread, (side+1)/2, 2+t];
        };
        for (let segment=0; segment<4; segment++) {
            const start = segment/4, end = (segment+1)/4;
            const left = edge(start,-1), right = edge(start,1);
            const nextLeft = edge(end,-1), nextRight = edge(end,1);
            for (const face of [[left,right,nextLeft],[right,nextRight,nextLeft]]) {
                water.triangle(face);
                water.triangle(face,true);
            }
        }
    }
}

basin(.331,.54);
basin(.663,.327);
basin(.945,.175);
overflow(.953,.665,.201,.262,6,.026,.16);
overflow(.674,.334,.368,.447,8,.032,.32);

const stone = model('Three complete stone basins, plinth, supports and spout');
function stoneSolid(profile, edgeSwatches) {
    const sides = 16;
    const ring = (radius, y, i, swatch) => {
        const angle = i * 2*Math.PI / sides;
        return [radius * Math.cos(angle), y, radius * Math.sin(angle), (swatch + .5)/32, 0];
    };
    const [topRadius, top] = profile[0];
    const [bottomRadius, bottom] = profile.at(-1);
    for (let side = 0; side < sides; side++) {
        stone.triangle([ring(0, top, side, 5), ring(topRadius, top, side+1, 5), ring(topRadius, top, side, 5)]);
        for (let edge = 0; edge < profile.length-1; edge++) {
            const swatch = edgeSwatches[edge] ?? 5;
            const [a,b] = [profile[edge], profile[edge+1]];
            const p = ring(...a, side, swatch), q = ring(...a, side+1, swatch);
            const r = ring(...b, side, swatch), s = ring(...b, side+1, swatch);
            stone.triangle([p,s,r]);
            stone.triangle([p,q,s]);
        }
        stone.triangle([ring(0, bottom, side, 4), ring(bottomRadius, bottom, side, 4),
            ring(bottomRadius, bottom, side+1, 4)]);
    }
}
stoneSolid([[.460,.266],[.550,.336],[.565,.352],[.625,.352],[.650,.334],[.650,.279],
    [.610,.247],[.610,.225],[.667,.225],[.696,.190],[.696,.055],[.665,0]], [5,6,6,5,5,4,5,6,5,5,4]);
stoneSolid([[.236,.596],[.328,.653],[.337,.673],[.356,.673],[.377,.651],
    [.377,.594],[.356,.568],[.240,.539]], [5,6,6,5,5,4,4]);
stoneSolid([[.119,.892],[.161,.930],[.176,.952],[.190,.952],[.208,.934],
    [.208,.886],[.191,.862],[.105,.843]], [5,6,6,5,5,4,4]);
// Supports overlap the closed bases by a few millimetres to hide any seams.
stoneSolid([[.102,.557],[.122,.533],[.093,.471],[.093,.344],[.139,.321],[.139,.258]], [5,6,5,5,4]);
stoneSolid([[.074,.853],[.085,.828],[.062,.775],[.062,.704],[.097,.677],[.097,.587]], [5,6,5,5,4]);
stoneSolid([[.019,1.08],[.027,1.072],[.027,1.011],[.044,.999],[.044,.884]], [6,5,5,4]);
stone.checkClosed();
water.save('fountain-water');
stone.save('fountain-basin');
