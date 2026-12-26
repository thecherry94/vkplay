// A mesh that arrives while the scene runs: a file is read and becomes one thing, in the form in which the tables of the card have it. For threads that have time; no GPU involved.
// Who brings it to the card is meshes.h.
#pragma once

#include "base/compact_triangles.h"
#include "base/model.h"
#include "base/model_data.h"
#include "base/vertex_pack.h"

#include <filesystem>
#include <string>
#include <vector>

// How much of each table something takes, or the first number of its own in each.
struct ArrivalRoom {
    uint32_t vertices = 0, attributes = 0;      // attributes: 32-bit words
    uint32_t indices = 0, triangles = 0, materials = 0;
    bool operator==(const ArrivalRoom&) const = default;
};

struct Arrival {
    ModelData data;                             // one node at the origin, one mesh, a part for each material; numbers count from 0
    PackedVertices packed;                      // likewise
    std::vector<CompactTriangle> triangles;
    std::vector<GpuInstance> rows;              // one for each part, as if it stood at the origin
    std::vector<uint32_t> first_triangle;       // of each part
    std::vector<float> rises;                   // rise_of
};
// Reads the file and makes one mesh of all that stands in it. Says why that is not possible; empty: done.
// Refused is what would need tables that are made when a scene is loaded: joints, movements, wind that bends, panes and clear bodies. What glows, glows, but no list of lamps knows it.
std::string arrival_read(const std::filesystem::path& file, const PictureSettings& pictures, Arrival& out);
// The same with a model that has been read already.
std::string arrival_from(ModelData&& model, Arrival& out);
ArrivalRoom arrival_needs(const Arrival& arrival);

// book-begin: arrival-shift
// Everything counts from 0 until somebody knows where it will lie. Then all numbers are shifted, once: of the rows, of the triangles, which name their material, and of the
// parts, from which the structure is built.
void arrival_shift(Arrival& arrival, const ArrivalRoom& to);
// book-end: arrival-shift
