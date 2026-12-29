// A mesh that arrives while the scene runs: a file is read and becomes one thing, in the form in which the tables of the card have it. For threads that have time; no GPU involved.
// Who brings it to the card is meshes.h.
#pragma once

#include "base/accel_plan.h"
#include "base/compact_triangles.h"
#include "base/model.h"
#include "base/model_data.h"
#include "base/vertex_pack.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

struct Arrival {
    ModelData data;                             // one node at the origin, one mesh, a part for each material; numbers count from 0
    PackedVertices packed;                      // likewise
    std::vector<CompactTriangle> triangles;
    std::vector<GpuInstance> rows;              // one for each part, as if it stood at the origin
    std::vector<uint32_t> first_triangle;       // of each part
    std::vector<float> rises;                   // rise_of
    std::vector<ModelDraw> draws;               // of each part
    AccelPlan plan;                             // one structure, placed once
};
// To build the structure of 500,000 triangles costs the picture 0.7 ms even on the second queue, of 100,000 nothing that can be measured (RTX 3080, 99th percentile). So a larger
// mesh is cut into pieces that lie side by side, each with at most so many.
constexpr uint32_t kMostTrianglesInOne = 100'000;
constexpr uint32_t kMostPieces = 64;
// Leaves only the objects of that name. False: there is none.
bool arrival_only(ModelData& model, std::string_view object);
// All that stands in the model as one mesh, or cut into several.
std::vector<ModelData> arrival_pieces(const ModelData& model, uint32_t most = kMostTrianglesInOne);

// Reads the file and makes one mesh of all that stands in it. Says why that is not possible; empty: done.
// Refused is what would need tables that are made when a scene is loaded: joints, movements, wind that bends, panes and clear bodies. What glows, glows, but no list of lamps knows it.
// object: only that one of the file, by its name; empty: all of it.
std::string arrival_read(const std::filesystem::path& file, const PictureSettings& pictures, std::vector<Arrival>& out, uint32_t most = kMostTrianglesInOne, std::string_view object = {});
// The same with a model that has been read already. The pictures are with the first piece; all pieces have the same materials.
std::string arrival_from(ModelData&& model, std::vector<Arrival>& out, uint32_t most = kMostTrianglesInOne);
ArrivalRoom arrival_needs(const Arrival& arrival);

// book-begin: arrival-shift
// Everything counts from 0 until somebody knows where it will lie. Then all numbers are shifted, once: of the rows, of the triangles, which name their material, and of the
// parts, from which the structure is built.
void arrival_shift(Arrival& arrival, const ArrivalRoom& to);
// book-end: arrival-shift
