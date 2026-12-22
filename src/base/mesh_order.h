// The order of triangles and vertices. The picture does not depend on it, the
// time to draw it does.
#pragma once

#include "base/model_data.h"

// Reorders the triangles of each primitive so that neighbours follow each
// other and the GPU can reuse vertices it has just computed, then numbers the
// vertices in the order they are used and drops double and unused ones.
//
// Everything that says "triangle 17" (what a ray hit, above all) means the
// order in ModelData::indices. The GPU's index buffer and the acceleration
// structures are both made from that array, so they agree as long as this is
// called before either is made, and never afterwards.
void mesh_order_optimize(ModelData& data);
