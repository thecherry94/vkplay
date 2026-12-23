"""An eye that follows what it looks at.

While the camera moves, a wall glides over the screen, and the eye glides along with it.
A wrong shadow that sticks to the wall then stands still for the eye, and only what
changes on the wall itself is seen to change. So before a film is judged, every frame is
shifted to where things stand in the frame in the middle.

That needs to know how far away everything is: one picture of distances per flight.
"""
import math

import numpy as np

def tall(fov):
    return 2 * math.tan(math.radians(fov) / 2)  # height of the picture one metre in front of the camera


FOV = 60    # degrees from top to bottom, unless somebody says otherwise


def forward(yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    return np.array([-math.sin(y) * math.cos(p), math.sin(p), -math.cos(y) * math.cos(p)])


def axes(yaw, pitch):
    """Of the camera: to the right, up, ahead."""
    ahead = forward(yaw, pitch)
    right = np.cross(ahead, [0, 1, 0])
    right /= np.linalg.norm(right)
    return right, np.cross(right, ahead), ahead


# book-begin: follow
def points(pose, distances, fov=FOV):
    """The place in the world that every pixel shows."""
    height, width = distances.shape
    right, up, ahead = axes(*pose[3:])
    y, x = np.mgrid[0:height, 0:width] + 0.5
    ray = ahead + ((x - width / 2) / height * tall(fov))[..., None] * right + ((height / 2 - y) / height * tall(fov))[..., None] * up
    return np.array(pose[:3]) + ray / np.linalg.norm(ray, axis=2, keepdims=True) * distances[..., None]


def seen_at(pose, places, height, width, fov=FOV):
    """Where a camera sees those places, in pixels, and which of them are in its picture."""
    right, up, ahead = axes(*pose[3:])
    way = places - np.array(pose[:3])
    depth = np.maximum(way @ ahead, 1e-3)
    x = way @ right / depth / tall(fov) * height + width / 2 - 0.5
    y = height / 2 - way @ up / depth / tall(fov) * height - 0.5
    return x, y, (x >= 0) & (x <= width - 1) & (y >= 0) & (y <= height - 1)


def follow(films, poses, distances, fov=FOV):
    """The same films with everything where it stands in the middle frame, and what is in view all the time.

    `films`: brightness, [frame, row, column]. `distances`: from the camera of the middle frame, in metres."""
    height, width = distances.shape
    places = points(poses[len(poses) // 2], distances, fov)
    followed, in_view = [np.empty_like(film) for film in films], np.ones((height, width), bool)
    for i, pose in enumerate(poses):
        x, y, inside = seen_at(pose, places, height, width, fov)
        in_view &= inside
        for new, film in zip(followed, films):
            new[i] = between_pixels(film[i], x, y)
    return followed, in_view
# book-end: follow


def between_pixels(picture, x, y):
    """The mean of the four nearest pixels, the closer the more; beyond the edge, the edge."""
    height, width = picture.shape
    x, y = np.clip(x, 0, width - 1.001), np.clip(y, 0, height - 1.001)
    left, top = x.astype(int), y.astype(int)
    a, b = x - left, y - top
    return ((picture[top, left] * (1 - a) + picture[top, left + 1] * a) * (1 - b)
            + (picture[top + 1, left] * (1 - a) + picture[top + 1, left + 1] * a) * b)
