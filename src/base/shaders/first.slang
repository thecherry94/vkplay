// The first pipeline of a program: made alone, before all others, and never used. See PipelineBatch.
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_first() {}
