// Round things made of few triangles, and the ray from there to the sun (book, "Round things from few triangles"). The arithmetic on the
// processor, in double precision: for the reference path tracer, for the tests, and to find out when a model is loaded which of its meshes are so
// coarse that anybody sees it. What the shaders do is in shaders/roundness.slang.
#pragma once

#include "base/model_data.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>

// How far the smooth surface that the corner normals describe lies above the flat triangle, in metres, at the place that `corners` are seen from.
// normals: of length 1; like `plane`, the triangle's own, on the side of whoever looks.
double round_rise(const glm::dvec3 (&corners)[3], const glm::dvec3 (&normals)[3], glm::dvec3 plane);
// And how much of that a ray to the sun needs which stands at this height above the triangle (sine): all of it up to 14 degrees, nothing from 30 on.
double round_rise_towards(double rise, double height);
// Less than this is nothing: a tenth of a millimetre.
constexpr double kLeastRise = 1e-4;

// book-begin: coarse
// What makes a mesh coarse: over a quarter of it the smooth surface lies more than kCoarseRise above the triangles. Found by looking, from 1.5 m away in
// a low sun. On balls of 2 to 20 cm and 16 to 56 sides the angular shadows can be seen where the greatest rise is 2 mm and more, whatever their size; those
// are the ones with 1.3 mm over a quarter. The faces of our people, where one sees them best, have 0.8 to 1.1 mm.
// Triangles whose corners lean by less than kCoarseLean do not count: on uneven walls that lean by up to 4 degrees nothing can be seen even where the
// sun runs along them. And a quarter, because walls and floors with round edges show nothing either, and they fill most of a picture.
constexpr float kCoarseLean = 5.0f;         // degrees
constexpr float kCoarseRise = 0.00075f;     // metres
constexpr float kCoarseShare = 0.25f;
// The rise that so much of the surface reaches; 0: less of it is round at all. In the units of the mesh; of one with joints as it was
// modelled (gltf_skins.cpp makes metres of it).
float coarse_rise(std::span<const ModelVertex> vertices, std::span<const uint32_t> indices, float share = kCoarseShare);
// Not leaves, glass and what is bare: their pixels have another mark (shaders/surface_mark.slang).
bool may_be_coarse(const MaterialData& material);
// Decided once for each object, by its size and not by how far away it is: nothing may change while somebody walks up to it.
bool is_coarse(const ModelData& data, const Instance& instance);
// The same in two halves, for things that get their place later (comings.h): the rise of a part of a mesh, 0 if it does not count, and whether that shows at this size.
float rise_of(const ModelData& data, uint32_t primitive);
bool rise_shows(float rise, const glm::mat4& world);
// Whether there is anything of the kind, and a line about it in the log.
bool say_what_is_coarse(const ModelData& data);
// book-end: coarse
