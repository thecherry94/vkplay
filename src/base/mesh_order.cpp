#include "base/mesh_order.h"

#include <meshoptimizer.h>

// book-begin: mesh-order
void mesh_order_optimize(ModelData& data)
{
    std::vector<ModelVertex> vertices;
    vertices.reserve(data.vertices.size());
    std::vector<uint32_t> remap;
    for (Primitive& p : data.primitives) {
        uint32_t* indices = data.indices.data() + p.first_index;
        const ModelVertex* from = data.vertices.data() + p.first_vertex;

        // Vertices that are equal in every byte become one.
        remap.resize(p.vertex_count);
        size_t count = meshopt_generateVertexRemap(remap.data(), indices, p.index_count, from, p.vertex_count, sizeof(ModelVertex));
        std::vector<ModelVertex> unique(count);
        meshopt_remapVertexBuffer(unique.data(), from, p.vertex_count, sizeof(ModelVertex), remap.data());
        meshopt_remapIndexBuffer(indices, indices, p.index_count, remap.data());

        meshopt_optimizeVertexCache(indices, indices, p.index_count, count);

        const size_t first = vertices.size();
        vertices.resize(first + count);
        count = meshopt_optimizeVertexFetch(vertices.data() + first, indices, p.index_count, unique.data(), count, sizeof(ModelVertex));
        vertices.resize(first + count);
        p.first_vertex = static_cast<uint32_t>(first);
        p.vertex_count = static_cast<uint32_t>(count);
    }
    data.vertices = std::move(vertices);
}
// book-end: mesh-order
