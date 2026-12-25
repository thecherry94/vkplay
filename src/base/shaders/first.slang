// The first pipeline of a program: made alone, before all others, and never used. See PipelineBatch. Its number is another one
// at each start, or the driver would find it on disk and have nothing to translate. The address is there so that the number counts.
[[vk::constant_id(0)]] const uint kAlwaysNew = 0;
[[vk::push_constant]] ConstantBuffer<uint*> nowhere;

[shader("compute")]
[numthreads(1, 1, 1)]
void cs_first() { *nowhere = kAlwaysNew; }
