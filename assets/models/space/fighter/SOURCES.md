# The player's fighter: where everything comes from

Shape, textures, letters and numbers are calculated by `tools/space/fighter.py` and `paint_fighter.py` in Blender 5.2; nothing was taken from anybody's file, and no design was copied. "Tern", "Lantern Sqn" and all inscriptions are invented. Make it again (five minutes, processor only):

    blender --background --factory-startup -t 4 --python tools/space/fighter.py -- assets/models/space/fighter

Then `python3 tools/space/check_ship.py assets/models/space/fighter/fighter.gltf --catch` (test `space_fighter_file`). Another version of Blender may write other bytes.
