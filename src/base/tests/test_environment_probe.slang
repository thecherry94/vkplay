// Runs the environment lookups on the GPU for test_environment_gpu.cpp.
import environment;
import sky;

struct Query {
    float4 u;             // xy: random numbers for environment_sample
    float4 direction;     // for environment_light, environment_pdf and sky_light
};
struct Result {
    float4 sampled;       // direction, pdf
    float4 sampled_light;
    float4 light_pdf;     // of Query::direction
    float4 sky;
};
struct Push {
    Query* queries;
    Result* results;
    EnvironmentRef environment;
    uint count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(64, 1, 1)]
void evaluate(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Query q = push.queries[id.x];
    const EnvironmentSample s = environment_sample(push.environment, q.u.xy);
    Result r;
    r.sampled = float4(s.direction, s.pdf);
    r.sampled_light = float4(s.light, 0);
    r.light_pdf = float4(environment_light(push.environment, q.direction.xyz), environment_pdf(push.environment, q.direction.xyz));
    r.sky = float4(sky_light(q.direction.xyz, 0), 0);
    push.results[id.x] = r;
}
