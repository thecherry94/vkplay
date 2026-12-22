// Is something in view at all? Objects outside the camera's view need not be
// drawn.
#pragma once

#include <glm/glm.hpp>

struct Frustum {
    // Left, right, top, bottom, near. xyz: normal pointing inwards; a point p
    // is on the inner side if dot(xyz, p) + w >= 0. There is no far plane.
    glm::vec4 planes[5];
};

Frustum frustum_from(const glm::mat4& view_proj);

// False only if the box is certainly out of view. Boxes near a corner of the
// view may be reported as visible although they are not.
bool frustum_sees_box(const Frustum& frustum, glm::vec3 min, glm::vec3 max);
