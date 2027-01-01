"""The skin of our ships on one flat square, for drawings of ships that do not exist yet: the plates, seams, lids and screws of tools/space/plated.py, 16 x 16 m, laid on from three sides by ship_drawing.py.

  python3 tools/draw/plate_sheet.py <out.png>
red: how light a plate is, 0.8 is as its paint says (seams are dark); green: its height, 1 at the skin and 0 a centimetre below; blue: how rough, 0.5 is as its paint says."""
import os
import sys
import types
from unittest import mock

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "space"))

SIDE, METRES = 2048, 16.0


def main(out):
    for name in ("bpy", "bmesh", "mathutils", "mathutils.bvhtree"):          # plated.py needs nothing of Blender, but what it imports does
        sys.modules.setdefault(name, mock.MagicMock())
    import plated
    at = (np.arange(SIDE, dtype=np.float32) + 0.5) / SIDE * METRES
    z, x = np.meshgrid(at, at, indexing="ij")
    p = np.stack((x.ravel(), np.zeros(SIDE * SIDE, np.float32), z.ravel()), 1)
    look = plated.Look(types.SimpleNamespace(at=p, normal=np.tile(np.array([[0, 1, 0]], np.float32), (len(p), 1))))
    plated.field(look, np.ones(len(p), bool), lambda q: q[:, 0], lambda q: q[:, 2], (0.0, METRES, 0.0, METRES), 7, size=(1.1, 3.4), seam=0.011, things=0.55, screws=0.25)
    tone = np.clip(0.8 * (1 + 0.55 * (look.tint - 1)) * (1 - 0.78 * look.dark) * (1 - 0.25 * look.marks), 0, 1)
    sheet = np.stack((tone, np.clip(1 + look.height / 0.010, 0, 1), np.clip(0.5 + look.gloss, 0, 1)), 1).reshape(SIDE, SIDE, 3)
    Image.fromarray((255 * sheet + 0.5).astype(np.uint8)).transpose(Image.FLIP_TOP_BOTTOM).save(out)


if __name__ == "__main__":
    main(sys.argv[1])
