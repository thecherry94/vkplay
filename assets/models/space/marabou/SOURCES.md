# The raiders' heavy ship: where everything comes from

Shape, textures, letters and numbers are calculated by `tools/space/marabou.py`, `raider.py` and `paint_raiders.py` in Blender 5.2; nothing was taken from anybody's file, and no design was copied. The names, the claw's mark and all inscriptions are invented. Make it again (about five minutes, processor only):

    blender --background --factory-startup -t 4 --python tools/space/marabou.py -- assets/models/space/marabou

Then `python3 tools/space/check_ship.py assets/models/space/marabou/marabou.gltf --catch` (test `space_marabou_file`). Another version of Blender may write other bytes.
