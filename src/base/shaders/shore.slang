// The edge of a lake: what lies in the water or gets splashed is wet, and wet stones are darker than dry ones, more colourful, and they shine. For whoever reads a surface there: the G-buffer,
// the pass of the lake for its ground, and the reference.
module shore;

import pbr;
import water;
import wet;

// Deliberate mistakes (--set break=N).
static const uint kStonesStayDry = 1003,    // neither water nor waves change them
                  kNothingRunsUp = 1004;    // no wave comes further than the water

// Small waves run up the shore, further than they are high; how far is known for smooth slopes (Hunt 1959): height * slope / sqrt(height / length). With 3.5 cm, 0.7 m and a slope of
// 1 in 6 that is 2.6 cm, and one wave in fifty gets half as far again. Between stones water climbs a little by itself.
static const float RUNS_UP = 0.045, RAGGED = 0.022, FADES = 0.02;      // metres above the level: up to where it is wet, how uneven that line is, and how wide

// book-begin: wet-stone
// Two reasons why stones are darker when they are wet. A film of water sends back down half of what comes up through it (soaked_color): that is what a lake does by itself, for the light of its ground has
// to pass its surface. And water fills the pores and scratches of the stone, where light in air is thrown back at once, before it has met the colour. Granite reflects 0.35 when dry and 0.15 to 0.2 when
// wet; the film explains 0.22.
float3 filled(float3 color) { return pow(max(color, 0), 1.3); }

public void shore_on(inout Surface s, Water* w, float3 at, float porosity, uint mistake)
{
    const float above = at.y - w.level.x;
    if (above > RUNS_UP + RAGGED + FADES || !in_pool(w, at.xz) || mistake == kStonesStayDry) return;
    const float into = porosity * (1 - s.metallic);
    if (above < 0) {
        s.base_color = lerp(s.base_color, filled(s.base_color), into);
        return;
    }
    const float line = RUNS_UP + RAGGED * (2 * foam_noise(at.xz * 1.7, 211).x - 1) + 0.4 * RAGGED * (2 * foam_noise(at.xz * 9, 212).x - 1), wetness = 1 - smoothstep(line, line + FADES, above);
    s.base_color = lerp(s.base_color, soaked_color(filled(s.base_color), mistake), into * wetness);
    s.roughness = min(s.roughness, lerp(s.roughness, 0.25, wetness));
    if (s.finish == kBare && wetness > 0.5) s.finish = kSkin;
    // What the last wave has left on it: a film, as smooth as water, and some bubbles where it ends.
    const float film = surf_runs_up(w, at.xz) - above;
    if (film > 0 && mistake != kNothingRunsUp) {
        s.roughness = min(s.roughness, lerp(0.25, 0.07, smoothstep(0, 0.004, film)));
        const float bubbles = foam_noise(at.xz * 160, 216).x * foam_noise(at.xz * 23, 217).y;
        s.base_color = lerp(s.base_color, float3(0.6), (1 - smoothstep(0.0005, 0.003, film)) * smoothstep(0.25, 0.6, bubbles) * 0.4);
    }
}
// book-end: wet-stone
