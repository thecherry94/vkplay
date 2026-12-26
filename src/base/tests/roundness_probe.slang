// What roundness.slang and surface_mark.slang make of a list of questions, for test_roundness.
import roundness;
import surface_mark;

struct Asked {
    float4 corners[3];          // seen from the place in question
    float4 normals[3];
    float4 plane;               // w: a mistake
    float4 to_sun;
    float4 mark;                // kind, material, rise, behind a window
};
struct Answer {
    float rise, towards;        // how far above the triangle, and how much of that a ray to the sun needs
    float grazes;               // whether anybody asks for it
    float number;               // the mark as it is written
};
struct Read {
    float kind, material, rise, behind_window;
};
struct Probe {
    Asked* asked;
    Answer* answers;
    float* numbers;             // marks as an image has kept them
    Read* read;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

[shader("compute")]
[numthreads(8, 8, 1)]
void ask_rise(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    const Asked a = probe.asked[i];
    const float3 corners[3] = {a.corners[0].xyz, a.corners[1].xyz, a.corners[2].xyz}, normals[3] = {a.normals[0].xyz, a.normals[1].xyz, a.normals[2].xyz};
    const uint mistake = uint(a.plane.w);
    Answer answer;
    answer.rise = rise_of(corners, normals, a.plane.xyz, mistake);
    answer.towards = rise_towards(answer.rise, a.plane.xyz, a.to_sun.xyz, mistake);
    answer.grazes = sun_grazes(a.plane.xyz, normalize(normals[0] + normals[1] + normals[2]), a.to_sun.xyz, mistake) ? 1 : 0;
    answer.number = write_mark(uint(a.mark.x), uint(a.mark.y), a.mark.z, a.mark.w > 0);
    probe.answers[i] = answer;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void ask_mark(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    const SurfaceMark m = read_mark(probe.numbers[i]);
    probe.read[i] = {float(m.kind), float(m.material), m.rise, m.behind_window ? 1 : 0};
}
