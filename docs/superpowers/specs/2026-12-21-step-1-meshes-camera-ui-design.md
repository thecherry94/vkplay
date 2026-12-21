# Step 1 — meshes, depth, camera, textures, UI

Date: 2026-12-21
Status: awaiting approval
Builds on: `2026-12-21-vulkan-playground-foundation-design.md` (step 0, done)

## Intent

Philipp restated the big goal: at some point we have a framework / engine
that we can use to render photo-realistic graphics in real time. Step 0
gave us a triangle and a loop in which Claude checks its own images.

Step 1 turns the triangle program into something you can move around in:
textured 3D objects, correct occlusion, a free camera, and an on-screen
panel. Every later step (glTF scenes, ray tracing, the path tracer) needs
exactly these pieces, so they are built once, as reusable parts of
`src/base`, not inside a demo.

## What the engine goal changes (Claude's reading)

- `src/base` is the engine in embryo. A capability enters it when a scene
  first needs it, as a small module in the existing style (plain structs,
  free functions, one responsibility per file).
- Scenes stay thin: they describe what to show and call into `base`.
- No structure ahead of need. The large pieces get designed at the step
  that first needs them: scene description and material system at step 2
  (glTF), ray-tracing resources at step 3, frame-graph-like ordering of
  passes at step 5. Designing them now would be guessing.
- Making `base` usable from a second program (own name, public headers,
  install rules) waits until a second program exists. Cost of waiting: a
  rename.

## Goals

1. A scene `shapes`: a textured cube and a sphere on a checkered ground,
   lit by one sun-like light, correct from every viewing angle.
2. A fly camera in the interactive window.
3. Any view can be reproduced from the command line, so Claude can look at
   a scene from several sides without a human, and Philipp can hand Claude
   a view he found ("look at this: `--camera ...`").
4. A Dear ImGui overlay with frame time, GPU, resolution and camera pose,
   plus a place for each scene's own controls.
5. The reusable parts live in `src/base`; the triangle scene keeps working
   and gets shorter by using them.

## Non-goals

- Loading model files (glTF is step 2). Step 1 meshes are generated in code.
- Physically based shading, shadows, more than one light, transparency.
- Anti-aliasing (the later temporal passes cover it).
- Scene graph, entity system, material system, render graph.
- Shader hot reload, gamepad input, saved UI layouts.
- Setting scene UI values from the command line (added when a test needs it).

## Anti-goals

- A demo whose code has to be thrown away at step 2. What `shapes` needs
  must be in `base` in a form glTF meshes and textures can use unchanged.
- Images that only a human can judge. Each new capability gets an image
  check that fails without it.
- UI in the way of the checks: screenshots stay free of UI unless asked.

## Approaches

1. **The interactive core first (chosen).** Meshes, depth, camera,
   textures, UI as reusable base modules, shown by one small scene. Not
   photo-real yet, but every later step stands on it, and the camera and UI
   are what make later debugging fast.
2. **Jump to ray tracing now.** The shortest way to a striking image. But
   it would need a camera, mesh and texture upload anyway, built in a hurry
   underneath something much harder, with no panel to switch debug views
   and no rasterized picture to compare against when a ray-traced one is
   wrong.
3. **Engine architecture first.** Design scene description, materials and
   pass ordering before adding features. It would feel like progress on
   "the engine", but with one triangle as the only user the design would be
   guesses, and guesses at that level are expensive to undo.

Philipp handed the how to Claude; Claude picked 1.

## Decisions (all Claude's calls)

**Conventions (fixed now, because everything later depends on them)**
- Right-handed world, +Y up, metres. At yaw 0 the camera looks along −Z.
  This is glTF's convention, so step 2 needs no conversion.
- Camera pose is position + yaw + pitch in degrees (no roll). Positive yaw
  turns left, positive pitch looks up.
- Vertical field of view: 60° unless a scene sets another value with its
  starting pose. It cannot be changed at run time in this step, so a pose
  alone always reproduces a view.
- The projection matrix carries Vulkan's Y flip. The viewport keeps a
  positive height, and clip space is plain Vulkan from there on (step 3
  generates rays from the inverse of the same matrix).
- Depth: reversed (near = 1, far = 0), infinite far plane, 32-bit float,
  near plane 0.1 m. Best precision for large scenes, and no far plane to tune.
- Meshes are counter-clockwise seen from outside; back faces are culled.
- Colour textures are sRGB, 8 bit, with a full mip chain, trilinear
  filtering and 16× anisotropy.

**New base modules**
- Buffers and upload: create a GPU buffer, fill it through a staging copy.
- Images and textures: create a 2D image with view; build a texture with
  mip chain from RGBA8 pixels; a sampler. `image_io` gains reading PNG/JPG
  (stb_image).
- Mesh: one vertex layout (position, normal, texture coordinate), 32-bit
  indices; CPU mesh data → GPU mesh. Generators for cube, sphere and plane.
  Tangents are added with normal maps at step 2.
- Graphics pipeline helper: one description struct (shader, vertex layout,
  target formats, depth on/off, culling) → pipeline. The triangle scene
  moves onto it; its existing image tests guard the move.
- Camera: pose, view and projection matrices, the fly controller.
- UI: Dear ImGui v1.93.1 (GLFW + Vulkan backends, dynamic rendering).

**Scene interface**
- The base owns the camera. A scene supplies its starting pose; each frame
  it receives the camera matrices and the frame's time step.
- A scene is told when the image size changes (device idle at that point),
  so it can recreate size-dependent images such as its depth buffer.
- A scene may add its own widgets to the panel.
- A scene's create step receives the assets directory.

**Binding data to shaders**
- Push descriptors (core in Vulkan 1.4, present on both GPUs) for textures
  and per-frame data, push constants for per-object data. No descriptor
  pools or sets to manage yet.
- A single table of all textures ("bindless") replaces this at step 2,
  when materials multiply; ray tracing needs that form anyway.

**Camera control**
- Hold the right mouse button to look; W A S D to move, E / Q up and down,
  Shift for 4× speed, mouse wheel changes the speed. The UI takes the
  mouse and keyboard when the pointer is over it. F1 shows / hides the UI.
  Esc still closes.
- `--camera x,y,z,yaw,pitch` overrides the scene's starting pose. The panel
  shows the current pose in exactly this form.
- The time step is clamped to 0.1 s, so a pause (drag, breakpoint) does not
  fling the camera. This also closes the known gap "scene time jumps after
  a pause".

**UI and the image checks**
- The base draws the UI into the display image after the scene. The
  display image stays "the finished frame"; images a renderer needs before
  that belong to the scene.
- Screenshot mode: UI off by default, `--ui` turns it on. The self-test
  runs with the UI on, so it is exercised under validation and resizing.
- UI colours must look as Dear ImGui intends on our sRGB image (not washed
  out).

**The `shapes` scene**
- Ground plane 20 m × 20 m with a checker texture generated in code; a 1 m
  cube with a UV-grid texture loaded from a PNG in `assets/`; a sphere of
  0.5 m radius placed so that, from the starting pose, the cube hides part
  of it. Flat sky colour as background.
- Shading: texture × (sun term + constant ambient). Deliberately simple;
  step 2 replaces it.
- Scene panel: sun direction, and a switch to show surface normals as colour.
- `shapes` becomes the default scene; `triangle` stays selectable.

**Assets**
- `assets/` at the repository root. Looked up in this order: `--assets
  <dir>`, an `assets` folder beside the executable, the source tree's
  folder (path baked in at build time, so a fresh build runs as is).
- A `--assets` folder that does not exist is an error at start-up for
  every scene (exit code 1). If no folder is found by the fallbacks, only
  a scene that actually loads something fails, with the file named; the
  triangle scene and `--list-gpus` never depend on assets.
- The UV-grid texture is one we generate ourselves and commit, so there is
  no licence to track.

**Which GPU counts**
- The NVIDIA GPU is the gate, as in step 0. Before tagging, Claude runs the
  `shapes` screenshot once on the Intel GPU with validation and looks at
  it; a failure there is reported, not silently accepted.

## Tests (each written first and seen failing)

- Unit: camera matrices (a point on the near plane has depth 1, a very far
  one approaches 0; yaw and pitch turn the view as specified); mesh
  generators (index counts, unit normals, counter-clockwise from outside);
  mip level count; parsing of `--camera`, `--ui`, `--assets`.
- `shapes` from the starting pose: sky at the top, both checker colours on
  the ground, grid texture visible on the cube, the cube in front of the
  sphere where they overlap, sunlit faces brighter than shaded ones.
- `shapes` from the opposite side via `--camera`: now the sphere is in
  front of the cube.
- Texture minification, from its own low pose and small image size chosen
  so the far checker squares are well below one pixel: there the ground is
  close to the average of the two checker colours (mip chain in use), not
  a noisy mix.
- `--ui --screenshot` differs from the plain screenshot inside the panel
  area and is identical outside it.
- `--assets` pointing nowhere: exit code 1 for any scene. A missing texture
  file: exit code 1 with the file named.
- Everything from step 0 still passes; `--selftest` stays free of
  validation errors with depth buffer and UI being resized.

## Done when

- All tests above pass in debug and release.
- Claude has opened screenshots of `shapes` from at least three poses and
  one with `--ui`, and they look right.
- In the interactive window the fly camera and the panel work (Claude
  checks what it can by script; the feel of the controls is Philipp's to
  judge).
- `CLAUDE.md` describes the new modules, conventions, options and controls.
- Committed and tagged `step-1-interactive-core`.

## Left to the builder

- File names and exact function signatures of the new modules.
- How the Scene interface carries the additions (new virtuals with empty
  defaults, extra fields in the per-frame struct).
- Mesh tessellation, colours, light direction, starting pose of `shapes`.
- How the fly controller reads input from GLFW and yields to the UI.
- How the UI pass gets correct colours (for example an UNORM view of the
  display image).
- Descriptor pool for the UI backend; where `imgui.ini` goes or whether it
  is disabled.
- How the UV-grid PNG is generated.
- Pixel positions and tolerances of the image checks.

## Roadmap after this step (unchanged)

| Step | What | Result |
|------|------|--------|
| 2 | glTF scenes, physically based materials, rasterized; scene description, material system, bindless textures | Real models as a preview view |
| 3 | Ray tracing bring-up: acceleration structures, primary rays, hard shadows | First ray-traced frame |
| 4 | Path tracer: materials, HDR environment light, importance sampling, accumulation, tone mapping | First photo-real stills |
| 5 | Real-time: denoising, reprojection, smarter light sampling | Photo-real while moving |
| 6 | Larger scenes, many lights, volumes, upscaling | As far as 8 GB takes us |
