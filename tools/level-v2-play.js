// Playable configuration generated alongside the M27a geometry fixture.
const at = (x, y, north) => [x, y, -north];
const spot = (id, position, direction, innerAngle, outerAngle, range, intensity, color) =>
    ({ id, position, direction, innerAngle, outerAngle, range, intensity, color, enabled: true });
const torch = (range, intensity) => ({
    downAngle: 14, innerAngle: 12, outerAngle: 27, range, intensity, color: [.92, .96, 1], enabled: true,
});
const guard = (id, waypoints, initialYaw, extra = {}) => ({
    id, waypoints: waypoints.map(([x, north]) => at(x, 0, north)), initialYaw, ...extra,
});

const activation = {
    A: [[9001, 310, 101], []],
    B: [[9001, 310, 101, 104], []],
    C: [[9001, 104], [200]],
    D: [[9001, 104, 311], [200]],
    F: [[9001, 311, 4], [200]],
    G: [[9001, 311, 4], []],
    H: [[9001, 4], [201]],
    I: [[9001], [201]],
};
const courtyardLanterns = [[-27,6.62,3],[-20.1,6.45,8,.88],[-12.1,6.65,-12,.94],[-4.7,6.59,17]];
const localLights = {
    A: courtyardLanterns.map(([x, north, , scale = 1], index) =>
        spot(312 + index, at(x, 2.01 * scale, north), [0, -.78, .63],
            20, 32, 5.8, index === 0 ? 5.6 : 3.5, [1, .68, .31])),
};
const observationRoom = { name: 'F-Observation', id: 6000,
    floor: [[27.9, 30.85, 34, 39.45], [27, 32.8, 39.45, 44.7]],
    height: 3.6, ceiling: true, annexOf: 'F' };
const observationDoor = ['F-Observation-Door', 'N', 34, 29.375, 2.75];
const observationWindow = ['W9', 'X', 27, 39.9, 44.05, .55, 3.37];
// Exterior clerestory and gallery transom. Bars are solid casters, not decals.
const moonWindows = [
    ['C-South', 'N', 11, 13.05, 18.95, 1.62, 3.07],
    ['W3', 'X', 12, 30, 34, .95, 3.64],
];
const geometry = [
    ...[14.12, 15.95, 17.45].map((x, i) =>
        [2150+i, 'C-Mullion', x-.085, x+.085, 10.78, 11.04, 1.62, 3.07, 'door']),
    [2153, 'C-Transom', 13.05, 18.95, 10.94, 11.05, 2.20, 2.32, 'door'],
    ...[31.3, 32.7].map((n, i) =>
        [3680+i, 'G-Mullion', 11.78, 12.04, n-.09, n+.09, 2.4, 3.64, 'door']),
    [3682, 'G-Transom', 11.76, 12.06, 30, 34, 2.4, 2.56, 'door'],
    [1246, 'A-Bell-Target', 3.04, 3.66, 7.07, 7.73, 0, .018, 'stripe'],
    [1247, 'A-Lamp-Fixture', 9.56, 10.04, 5.64, 6.16, 2.66, 2.8, 'door'],
    [3144, 'F-Lamp-Fixture', 34.8, 35.2, 26.97, 27.33, 3.32, 3.58, 'door'],
    [3145, 'F-Waiting-Screen', 35.35, 38.85, 23.85, 24.05, 0, 2.1, 'wall'],
    [3146, 'F-Workbench-Bulb', 34.82, 35.18, 26.99, 27.31, 3.17, 3.32, 'glass'],
];
const overrides = new Map([
    // Keep staff patrol feet clear of the worktable and raise the monitor beam
    // past the handling shelves with the optical center still behind glass.
    [3140, [30.3, 32.65, 24.6, 27.6, 0, .95, 'cover']],
    [3, [24.306, 24.394, 26.09, 26.21, 0, 2.52, 'cover']],
    [4646, [8.5, 14.2, 47.3, 48.05, 0, 1.35, 'cover']],
    [1240, [8, 8.4, 1.05, 8.35, 0, 2.8, 'wall']],
    [1245, [3.8, 5.9, 6.5, 7.35, 0, .85, 'cover']],
    [372, [28.39, 29.01, 41.52, 42.04, 0, 1.1, 'door']],
]);
geometry.push(
    [1248, 'W8-Guard-Sill', 8, 8.4, 8.35, 10.85, 0, .75, 'wall'],
    [1249, 'W8-Guard-Glass', 8.125, 8.275, 8.35, 10.85, .75, 2.4, 'glass'],
    [1250, 'W8-Guard-Header', 8, 8.4, 8.35, 10.85, 2.4, 2.8, 'wall'],
    [1251, 'W8-North-Jamb', 8, 8.4, 10.85, 11, 0, 2.8, 'wall'],
);
const configuration = {
    protectedLights: true,
    lights: [{ source: 4, direction: [-.49, -.19, -.86], innerAngle: 54, outerAngle: 72,
        range: 36, intensity: 46, color: [1, .88, .57], enabled: true }],
    regionalLights: [
        spot(310, at(9.8, 2.58, 5.9), [0, -1, 0], 71, 78, 23, 22, [1, .85, .56]),
        { ...spot(311, at(35, 3.23, 27.15), [0, -1, 0], 51, 63, 12, 7, [.81, .91, 1]), breakableFixture: 3146 },
        ...Object.values(localLights).flat(),
    ],
    moon: { id: 9001, direction: [.58, -1, -1.35], intensity: .18, visualIntensityScale: 5, color: [.48, .66, 1], enabled: true },
    guards: [
        guard(100, [[21, 38.6]], 0, { hearingDistance: 0 }),
        guard(101, [[-4.5, 6], [-13, 6]], -90, { flashlight: torch(8.5, 5), hearingOccluded: true }),
        guard(102, [[36.4, 26.2], [36.4, 29], [33, 29], [33, 24.4], [36.4, 24.4]], 180, { hearingOccluded: true }),
        guard(103, [[9.8, 11.45]], 0),
        guard(104, [[25, 20.04], [19, 20.04]], -90, { flashlight: torch(8, 4), hearingOccluded: true }),
    ],
    monitors: [
        { id: 200, position: at(35.5, 1.65, 23.2), direction: [0, -.16, 1], halfAngle: 55, range: 9.5, enabled: true },
        { id: 201, position: at(16, 2.35, 46.65), direction: [0, -.23, -1], halfAngle: 78, range: 19, enabled: true },
    ],
    switches: [{ entity: 55, monitor: 200, seconds: 6 }],
};

module.exports = { activation, localLights, courtyardLanterns, geometry, overrides, configuration, moonWindows,
    observationRoom, observationDoor, observationWindow };
