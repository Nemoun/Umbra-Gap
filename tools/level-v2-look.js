// Colors are authored in sRGB and serialized as linear RGB for the shaders.
function rgb(hex) {
    return hex.match(/../g).map(byte => {
        const channel = parseInt(byte, 16) / 255;
        return Number((channel <= .04045 ? channel / 12.92 : ((channel + .055) / 1.055) ** 2.4).toFixed(6));
    });
}

const sky = ['30265c', '716292', '27244e'];
function look(environment, ambient, strength, fog, density, grade, palette, skyColors = sky) {
    const [zenith, horizon, ground] = skyColors.map(rgb);
    const [exposure, saturation, bloom] = grade;
    return { environment, ambient: rgb(ambient), ambientStrength: strength, zenith, horizon, ground,
        fog: rgb(fog), fogDensity: density, exposure, saturation, bloom,
        palette: palette.map(rgb) };
}

const looks = {
    A: look('garden', 'bfc1ff', .68, '554276', .007, [1.05, 1.00, .047], ['5b4878', '766981', 'a06545', '4a8061'],
        [sky[0], '594d75', sky[2]]),
    B: look('garden', 'aff0d1', .73, '3c6772', .006, [1.07, 1.12, .044], ['426759', '889983', '857150', '357a59']),
    C: look('gallery', 'b1d7cc', .65, '38615e', .004, [1.03, 1.00, .069], ['437463', '899284', 'ac8650', '365b5b']),
    D: look('gallery', 'b9d9e9', .78, '5a4564', .003, [1.00, 1.09, .041], ['665475', '8f7b77', 'a8784d', '4a6178']),
    F: look('studio', 'ffeecc', .64, '776145', .004, [1.04, 1.12, .061], ['9e684b', '9e936c', 'bc9049', '62755a']),
    G: look('gallery', 'acd5ca', .60, '3e5e64', .004, [1.07, 1.00, .064], ['427669', '818e80', 'b2804d', '334f58']),
    H: look('gallery', 'c1ded5', .63, '426371', .004, [1.06, 1.00, .055], ['497f70', '848e82', 'b79153', '3f5c65']),
    I: look('freight', 'c7d8ff', .76, '4b5977', .006, [1.05, 1.08, .044], ['64738d', '84919a', 'a2906e', '4e627f']),
};

// Neutral balance is .5 per channel. Contrast is the strength of the midtone curve.
const grades = {
    A: [[.43,.43,.68],.08], B: [[.34,.63,.54],.06],
    C: [[.72,.53,.35],.05], D: [[.37,.50,.69],.10],
    F: [[.69,.49,.33],.08], G: [[.32,.59,.63],.12],
    H: [[.39,.67,.52],.06], I: [[.38,.46,.63],.11],
};
for (const [key, [balance, contrast]] of Object.entries(grades))
    Object.assign(looks[key], {balance, contrast});
module.exports = looks;
