# Where this comes from

- `shapes.gltf`, `shapes.bin`: written by `make_space_shapes <this folder>` (`tools/make_space_shapes.cpp`), our own.
- `textures/rock_diff.jpg`, `rock_nor_gl.jpg`, `rock_arm.jpg`: "Rock Face 03" from [Poly Haven](https://polyhaven.com/a/rock_face_03), CC0, 2048 x 2048, unchanged (fetched on 2026-12-28).
- `things.txt`: the files the game takes its things from.
- `station/`: our own. The pictures of the hull are painted by `tools/space/panels.py`, `station.gltf` and `station.bin` are built by `tools/space/station.py`; both need numpy and give the same again. The shapes of worn paint, stains and scratches in them come from the scans `rust` and `concrete` of the night lane (`assets/models/night_alley/SOURCES.md`), CC0, from Poly Haven.
- `wrecks.gltf`, `wrecks.bin`: pieces of the three ships, torn by `python3 tools/space/wrecks.py assets/models/space`; they use the ships' textures. Test `space_wrecks_are_what_is_written`.
- `fighter/`, `skua/`, `marabou/`, `station/`: see the file of the same name in each of them, or `tools/space`.
- `cockpit/`, `cockpit.gltf`, `cockpit.bin`: our own. `python3 tools/space/paint_cockpit.py assets/models/space/cockpit <fonts>` paints the materials (letters: Rajdhani, OFL), `tools/space/cockpit.py` builds the model in Blender.
- `kin.gltf`, `kin.bin`, `kin/`: our own, `python3 tools/space/kin.py assets/models/space`: the Sparrow, the Lancer and the Bulwark out of the files of the fighter, the Skua and the Marabou, with other paint and more on them, and the Gnat. Test `space_kin_are_what_is_written`. The six pictures `kin/sparrow_*`: `tools/space/paint_sparrow.py`.
- `giants.gltf`, `giants.bin`, `harrier.gltf`, `harrier.bin`: our own, built by `tools/space/giants.py` and `tools/space/harrier.py` in Blender, with the pictures in `hull/`.
