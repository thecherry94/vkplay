# The umbrella mender's lane: where everything comes from

An original scene. The geometry, its design, the signs with their invented
letters and the file `night_alley.gltf` are written by `tools/night_alley`;
nothing was modelled after an existing place, brand, game or film. Camera
poses: `poses.txt`; what steams: `steam.txt`; the sign with a loose contact: `particles.txt`. `night_alley_moving.gltf` is the same scene with a little
wind; it shares all but the keys (`night_alley_moving.bin`) with the first.
The shop window of the mender, the vending machine and three windows of houses are thin glass (`KHR_materials_transmission`).

`night_alley_walker.gltf` adds somebody who walks through it, figure and walk made by
`tools/night_alley/walker.cpp` and `raincoat.cpp`, without any recording; it shares the other two .bin files.

## Somebody real, who is not in this repository

A person made by others can walk there instead. Nothing of theirs is committed; `scripts/fetch-person.cmake` downloads it into the
git-ignored `assets/downloaded/rocketbox`, checks it against `scripts/person.sha256`, and lets `make_night_alley --person` write
`assets/downloaded/night_alley_person/night_alley_person.gltf`, which shares the files of this folder.

| What | From | Licence |
|------|------|---------|
| Head, hands, trousers, skeleton and their pictures | "Male_Adult_03" of the [Microsoft Rocketbox Avatar Library](https://github.com/microsoft/Microsoft-Rocketbox), commit `0943055` | MIT, Copyright (c) 2020 Microsoft |
| One stride of his walk | `m_walk_neutral_01.max.fbx`, from the same library | the same |

Changed by us: only what the coat leaves to be seen is used, trousers are narrower below the knee, roughness is made from their pictures of
shine, the right arm holds an umbrella, eyes and lids move. Ours are the raincoat (`tools/night_alley/oilskin.cpp`) and how it falls
(`tools/cloth.cpp`), the rubber boots, the umbrella and the way. The book's picture `docs/book/figures/06-person.png` shows him.

## The files here

Make it again (the photographs are only needed for the textures):

    cmake -P scripts/fetch-night-alley-sources.cmake
    build/release/make_night_alley assets/models/night_alley assets/downloaded/night_alley_sources

## Painted by our own code (`tools/night_alley/textures.cpp`)

`night_sky.hdr`, `drops_*`, `grime_*`, `signs_base`, `signs_light`, `posters_base`,
`carton_base`, `menu_base`, `vending_side`, `windows_light`, `front_light`, `lantern_light`, `lantern_base`, `crate_base`, `crate_orm`, `crate_print`, `cans_base` (the last four: `crates.cpp`),
`coat_*` (`raincoat.cpp`). `ground_*` too, with the
stones and the colour of the asphalt taken from the photograph below.

## From photographs

All from Poly Haven, all CC0 1.0 (public domain, no attribution required;
https://polyhaven.com/license). Size 1k, the asphalt 2k. We changed the
colours of the `_base` files and compressed all files again. Checksums of
the originals: `scripts/night_alley.sha256`. The `_foot_` files are the same photographs
with our own stains of rain on the lowest 0.8 m, the `advert_` files the red bricks with
our own advertisement painted on them; `inside_base` is a brighter,
cleaner `render_base`.

| Our files | Original files | Asset | Author |
|-----------|----------------|-------|--------|
| `ground_*` | `asphalt_02_diff`, `_disp` | https://polyhaven.com/a/asphalt_02 | Rob Tuytel |
| `brick_dark_base`, `brick_dark_normal`, `brick_dark_orm` | `brick_wall_10_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/brick_wall_10 | Dimitrios Savva |
| `brick_red_base`, `brick_red_normal`, `brick_red_orm` | `red_brick_03_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/red_brick_03 | Rob Tuytel |
| `concrete_base`, `concrete_normal`, `concrete_orm` | `concrete_wall_006_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/concrete_wall_006 | Dario Barresi, Charlotte Baglioni |
| `render_base`, `render_normal`, `render_orm` | `concrete_wall_003_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/concrete_wall_003 | Dimitrios Savva, Rico Cilliers |
| `plaster_base`, `plaster_normal`, `plaster_orm` | `damaged_plaster_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/damaged_plaster | Amal Kumar |
| `tiles_base`, `tiles_normal`, `tiles_orm` | `long_white_tiles_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/long_white_tiles | Jenelle van Heerden, Sergej Majboroda |
| `paint_base`, `paint_normal`, `paint_orm` | `black_painted_planks_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/black_painted_planks | Dimitrios Savva |
| `cedar_base`, `cedar_normal`, `cedar_orm` | `japanese_cedar_planks_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/japanese_cedar_planks | Charlotte Baglioni, Rico Cilliers |
| `shutter_base`, `shutter_normal`, `shutter_orm` | `painted_metal_shutter_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/painted_metal_shutter | Dario Barresi, Rico Cilliers, Charlotte Baglioni |
| `iron_sheet_base`, `iron_sheet_normal`, `iron_sheet_orm` | `worn_corrugated_iron_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/worn_corrugated_iron | Jenelle van Heerden, Dimitrios Savva |
| `enamel_base`, `enamel_normal`, `enamel_orm` | `green_metal_rust_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/green_metal_rust | Rob Tuytel |
| `rust_base`, `rust_normal`, `rust_orm` | `rusty_metal_04_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/rusty_metal_04 | Amal Kumar |
| `tread_base`, `tread_normal`, `tread_orm` | `metal_plate_diff`, `_nor_gl`, `_arm` | https://polyhaven.com/a/metal_plate | Rob Tuytel |
