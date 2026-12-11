const fs = require('node:fs');
const path = require('node:path');

const lines = ['# Original low courtyard grass', 'vn 0 1 0'];
for (let blade = 0; blade < 15; blade++) {
    const angle = blade * 2.399963;
    const radius = .41 * Math.sqrt(blade / 14);
    const x = Math.cos(angle) * radius;
    const z = Math.sin(angle) * radius;
    const width = .016 + .004 * (blade % 3);
    const height = .065 + .009 * (blade % 6);
    const tangentX = Math.sin(angle) * width;
    const tangentZ = -Math.cos(angle) * width;
    const vertices = [
        [x - tangentX, 0, z - tangentZ],
        [x + tangentX, 0, z + tangentZ],
        [x + .065 * Math.cos(angle), height, z + .065 * Math.sin(angle)],
    ];
    lines.push(...vertices.map(vertex => 'v ' + vertex.map(value => value.toFixed(5)).join(' ')));
    const a = blade * 3 + 1;
    lines.push(`f ${a}//1 ${a + 1}//1 ${a + 2}//1`, `f ${a + 2}//1 ${a + 1}//1 ${a}//1`);
}

const file = path.join(__dirname, '../assets/models/grass-tuft.obj');
const contents = lines.join('\n') + '\n';
if (process.argv.includes('--check')) {
    if (fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n') !== contents) throw Error('Regenerate grass-tuft.obj');
} else {
    fs.writeFileSync(file, contents);
}
