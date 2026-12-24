// particles.slang once more, with flames that four pixels look at together (fs_flames_shared). In a file of its own:
// that takes an ability which not every GPU has, and a GPU must not even load a file that asks for one it lacks.
// particles.cpp takes this one if Gpu::quads_share.
#define FOUR_TOGETHER
#include "particles.slang"
