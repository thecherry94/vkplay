# The dyer's court: where everything comes from

An original scene. The geometry, its design and the file `showcase.gltf` are
written by `tools/make_showcase.cpp`; nothing was modelled after an existing
place, game or film. Camera poses: `poses.txt`; the fire below
the vat: `particles.txt`. `showcase_leaves.gltf` is the same scene with leaves that fall from the vine; it shares
all but their keys (`showcase_leaves.bin`) with the first.

Make it again (the photographs are only needed for the textures):

    cmake -P scripts/fetch-showcase-sources.cmake
    build/release/make_showcase assets/models/showcase assets/downloaded/showcase_sources

## Painted by our own code (`tools/showcase_textures.cpp`)

`limewash_*`, `glaze_*`, `weave_*`, `tied_cloth_base`, `copper_*`,
`water_normal`, `leaves_*`, `embers_*`, `paper_light`.

## From photographs

All from Poly Haven, all CC0 1.0 (public domain, no attribution required;
https://polyhaven.com/license, read 2026-12-22). Size 1k. We changed the
colours of the `_base` files and compressed all files again. Checksums of
the originals: `scripts/showcase.sha256`.

| Our files | Original files | Asset | Author |
|-----------|----------------|-------|--------|
| `stone_base`, `stone_normal`, `stone_orm` | `rock_01_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/rock_01 | Rob Tuytel |
| `clay_base`, `clay_normal`, `clay_orm` | `red_plaster_weathered_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/red_plaster_weathered | Amal Kumar |
| `beam_base`, `beam_normal`, `beam_orm` | `rough_wood_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/rough_wood | Rob Tuytel |
| `oak_base`, `oak_normal`, `oak_orm` | `oak_wood_planks_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/oak_wood_planks | Dimitrios Savva |
