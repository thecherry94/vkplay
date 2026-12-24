// particles.slang once more, but only with flames that four pixels look at together (fs_flames_shared). In a file of its own:
// that takes an ability which not every GPU has, and a GPU must not even load a file that asks for one it lacks. Some have it
// in fragment shaders and not in vertex shaders: so none of the other entry points is in here.
// particles.cpp takes this one if Gpu::quads_share.
#define FOUR_TOGETHER
#include "particles.slang"
