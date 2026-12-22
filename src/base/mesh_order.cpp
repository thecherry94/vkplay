#include "base/mesh_order.h"

#include "base/share_work.h"

#include <meshoptimizer.h>

// book-begin: mesh-order
void mesh_order_optimize(ModelData& data)
{
    // Each part has indices and vertices of its own, so parts can be done at
    // the same time.
    std::vector<std::vector<ModelVertex>> ordered(data.primitives.size());
    share_work(static_cast<uint32_t>(data.primitives.size()), work_threads(), [&](uint32_t k) {
        const Primitive& p = data.primitives[k];
        uint32_t* indices = data.indices.data() + p.first_index;
        const ModelVertex* from = data.vertices.data() + p.first_vertex;

        // Vertices that are equal in every byte become one.
        std::vector<uint32_t> remap(p.vertex_count);
        size_t count = meshopt_generateVertexRemap(remap.data(), indices, p.index_count, from, p.vertex_count, sizeof(ModelVertex));
        std::vector<ModelVertex> unique(count);
        meshopt_remapVertexBuffer(unique.data(), from, p.vertex_count, sizeof(ModelVertex), remap.data());
        meshopt_remapIndexBuffer(indices, indices, p.index_count, remap.data());

        // Triangles that share vertices follow each other; then vertices in
        // the order in which the triangles ask for them.
        meshopt_optimizeVertexCache(indices, indices, p.index_count, count);
        ordered[k].resize(count);
        count = meshopt_optimizeVertexFetch(ordered[k].data(), indices, p.index_count, unique.data(), count, sizeof(ModelVertex));
        ordered[k].resize(count);
    });

    data.vertices.clear();
    for (size_t k = 0; k < ordered.size(); ++k) {
        data.primitives[k].first_vertex = static_cast<uint32_t>(data.vertices.size());
        data.primitives[k].vertex_count = static_cast<uint32_t>(ordered[k].size());
        data.vertices.insert(data.vertices.end(), ordered[k].begin(), ordered[k].end());
    }
}
// book-end: mesh-order
