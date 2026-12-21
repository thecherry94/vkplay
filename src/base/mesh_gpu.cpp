// Meshes on the GPU: one vertex buffer, one index buffer.
#include "base/mesh.h"

#include <cstddef>

VertexLayout mesh_vertex_layout()
{
    // book-begin: vertex-layout
    // Must match `struct Vertex` and the vertex shader's inputs.
    static const VkVertexInputAttributeDescription attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, position)},
        {.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, normal)},
        {.location = 2, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(Vertex, uv)},
    };
    return {.stride = sizeof(Vertex), .attributes = attributes};
    // book-end: vertex-layout
}

bool mesh_upload(Gpu& gpu, const MeshData& data, Mesh& out)
{
    const bool ok = buffer_create_with_data(gpu, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, data.vertices.data(),
                                            data.vertices.size() * sizeof(Vertex), out.vertices) &&
                    buffer_create_with_data(gpu, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, data.indices.data(),
                                            data.indices.size() * sizeof(uint32_t), out.indices);
    if (!ok) {
        mesh_destroy(gpu, out);
        return false;
    }
    out.index_count = static_cast<uint32_t>(data.indices.size());
    return true;
}

void mesh_destroy(Gpu& gpu, Mesh& mesh)
{
    buffer_destroy(gpu, mesh.vertices);
    buffer_destroy(gpu, mesh.indices);
    mesh.index_count = 0;
}

// book-begin: mesh-draw
void mesh_draw(VkCommandBuffer cmd, const Mesh& mesh)
{
    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &mesh.vertices.buffer, &offset);
    vkCmdBindIndexBuffer(cmd, mesh.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, mesh.index_count, 1, 0, 0, 0);
}
// book-end: mesh-draw
