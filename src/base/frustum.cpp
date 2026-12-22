#include "base/frustum.h"

// book-begin: planes
Frustum frustum_from(const glm::mat4& view_proj)
{
    // A point is in the image when -w <= x <= w and -w <= y <= w in clip
    // space, and beyond the near plane when z <= w. x, y, z and w are the
    // rows of the matrix times the point, so each condition is a plane.
    const glm::mat4 rows = glm::transpose(view_proj);
    return {{
        rows[3] + rows[0],
        rows[3] - rows[0],
        rows[3] + rows[1],
        rows[3] - rows[1],
        rows[3] - rows[2],
    }};
}

bool frustum_sees_box(const Frustum& frustum, glm::vec3 min, glm::vec3 max)
{
    for (const glm::vec4& plane : frustum.planes) {
        // The corner furthest along the plane's normal. If even that one is
        // outside, the whole box is.
        const glm::vec3 corner = {plane.x > 0 ? max.x : min.x, plane.y > 0 ? max.y : min.y, plane.z > 0 ? max.z : min.z};
        if (glm::dot(glm::vec3(plane), corner) + plane.w < 0) return false;
    }
    return true;
}
// book-end: planes
