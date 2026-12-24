// Asks shaders/flames.slang for the light along single lines of sight, for test_particles.
import flames;

struct Line {
    float4 from;                // w: where one begins to see
    float4 way;                 // w: 0: alone; 1 to 4: which one of four that look together
    float4 ends;
};
struct Probe {
    FlameBed* bed;
    Line* lines;
    float4* light;              // w: flame_burns at `from`, one centimetre above the bed
    uint count, mistake;
    float seconds, strength;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_flames(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= probe.count) return;
    const Line l = probe.lines[id.x];
    float3 behind;
    const float3 light = flames_along(*probe.bed, l.from.xyz, l.way.xyz, l.from.w, l.ends.xy, probe.seconds, probe.strength, probe.mistake, behind,
                                      l.way.w > 0 ? 4 : 1, l.way.w > 0 ? uint(l.way.w) - 1 : 0);
    probe.light[id.x] = float4(light + behind,
                               flame_burns(*probe.bed, l.from.xz - probe.bed->middle.xz, probe.seconds));
}

// What the picture shows of light: `from` holds it, and in w the exposure.
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_shown(uint3 id : SV_DispatchThreadID)
{
    if (id.x < probe.count) probe.light[id.x] = flame_shown(probe.lines[id.x].from.xyz, probe.lines[id.x].from.w, probe.mistake);
}
