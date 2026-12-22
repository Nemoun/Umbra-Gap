// Project a travelling gust onto the same world-space axis for leaves and rooted plants.
const vec2 windAxis = vec2(.96,.28);
const vec2 crossWind = vec2(-.28,.96);
float windPhase(vec2 position, float t) {
    return t*.94-dot(position,windAxis)*.27;
}
vec2 plantWind(vec2 position, float t, float rate) {
    float phase = windPhase(position,t);
    float gust = .5+.5*sin(phase);
    float flutter = t*rate+dot(position,vec2(.91,.46));
    float bend = .12+.66*gust*gust+.23*sin(flutter);
    return windAxis*bend + crossWind*(.21*cos(flutter*1.37)+.09*sin(phase));
}
// Integrate positive downwind velocity since release. Stop sampling after landing.
vec2 leafDrift(vec2 position, float start, float age) {
    float phase = windPhase(position,start);
    float distance = .16*age+.12/.94*(cos(phase)-cos(phase+.94*age));
    return windAxis*distance;
}
