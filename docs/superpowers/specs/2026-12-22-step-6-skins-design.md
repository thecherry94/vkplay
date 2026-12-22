# Step 6, part 2: skins, geometry that deforms

Date: 2026-12-22
Status: built on branch `moving-things`, tested on the CPU; on the RTX 2000 Ada
all but the upscalers have run. The design is Claude's call and open to change. Research: `docs/superpowers/research/dynamic-worlds.md`

## Intent

A glTF file with skins moves in every renderer, and rays see the deformed
triangles. A vertex hangs on up to four joints; each joint is a node that
moves. No morph targets yet: they would be a sum in front of the same shader.

## The idea

Every placed mesh with a skin gets a range of its own in the vertex buffer we
already have. One compute shader writes that range anew in every frame, in
place, from the undeformed vertices, which lie in a buffer of their own:

    way[v] = new position - position[v];  position[v] = new position

So `StoredInstance` never changes, and rasterizer, rays, G-buffer and builds
find a vertex where they always did. The way each vertex has come needs no
second copy of the positions. It is exactly 0 when nothing has changed.

- **Places.** The vertices are written in the world; the object's matrix is
  the identity. (glTF: the node's own transform is ignored.) An object that is
  mirrored by its joints gets the corners of its triangles swapped when it is
  loaded, so nobody later has to know.
- **Normals** take the cofactors of the blended matrix, as rigid objects do, so
  joints that stretch unevenly are right. Tangents take the matrix itself.
- **Joint matrices** are worked out on the CPU (`moving_step`), one buffer per
  frame slot, read by the shader where they are.
- **Boxes for culling:** each joint has the box of the vertices that hang on
  it. A blended point lies between the points its joints would put it at, so
  the box around all moved boxes holds it.

## Structures

One bottom level per skinned object, not compacted, `ALLOW_UPDATE`.

- Refitted in every frame in which it has changed. Built anew when 30 refits
  have passed, the oldest first, at most 25 000 triangles per frame but always
  one. A refit keeps the tree and stretches its boxes, so rays get slower the
  further the pose is from the one it was built for. The number is a guess
  until `--set refits=N` has been measured on the GPU.
- Built for the first time in the first frame, by the same code.
- The top level is rebuilt every frame anyway.

Addresses, counts and `maxVertex` are the same in every frame, so what Vulkan
demands of a refit is checked once. Every frame checks what can change: joint
matrices (finite and not huge; else the skin keeps its last pose), and which
structure is refitted or built (never refitted before it was built, working
memory of its own, large enough for its kind of build).

## Order in a frame

    CPU  keys -> nodes -> joint matrices -> boxes -> which are built anew -> check
    GPU  wait for the last frame's readers of vertices and structures
         skin (compute)      -> vertices, ways
         refit or build      -> bottom levels
         top level, G-buffer, light as before

## What stays as it is

- **Triangles in one piece** (fast paths) hold positions, so deformed ones are
  marked and read the slow way. A bit of its own in the shader, so that scenes
  without skins keep theirs.
- **Light list:** deformed lamps are left out and found by chance.
- **Micromaps:** not for deformed meshes.
- Still scenes and rigid ones: the same shaders, the same pictures, no work.
- A skin whose joints never move is deformed once, when it is loaded, and is an
  ordinary still object from then on.

## Checking it

- `make_skin_scene`: a column between two joints with an exact answer, the same
  one mirrored, one whose joints stretch unevenly, one with a texture and holes.
- CPU: deformation against double precision; one joint equals a rigid object;
  the shader against plain C++; ways against the last frame; damaged files; the
  plan for refits (nobody starves, the budget holds); rays and pictures through
  `path_on_cpu` and `realtime_on_cpu`.
- GPU, from harmless to risky: skinning alone read back; one structure; rays
  against a search on the CPU; pictures; upscalers.
- Mistakes 160 to 166: inverse bind matrices left out, normals not turned, ways
  forgotten, refits left out (rays see the old pose), boxes at rest, triangles
  in one piece for deformed ones, weights of the wrong corner order.

## Non-goals

Morph targets, more than four joints per vertex (the strongest four count),
choosing or blending animations, dual quaternions, skins that are deformed less
often when they are far away.
