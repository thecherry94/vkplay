"""Is somebody to be seen behind the glass of a ship?   python3 tests/looks_in.py <picture> <x0> <y0> <x1> <y1> [share of its screens' light, 0.06]
In this part of the picture (shares of its width and height) there has to be a white helmet, and the blue-green light of screens around it. When the seat of the Shrike was built, the hull still lay over it, and through the
glass one saw plates."""
import sys

import numpy as np
from PIL import Image

picture = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(int)
h, w = picture.shape[:2]
x0, y0, x1, y1 = (float(a) for a in sys.argv[2:6])
part = picture[int(y0 * h):int(y1 * h), int(x0 * w):int(x1 * w)]
whole = part.shape[0] * part.shape[1]
helmet = ((part.min(axis=2) > 150) & (part.max(axis=2) - part.min(axis=2) < 40)).sum() / whole
lit = (part[..., 2] - part[..., 0] > 25).sum() / whole
print(f"helmet {100 * helmet:.1f} %, light of screens {100 * lit:.1f} %")
sys.exit(0 if helmet > 0.007 and lit > (float(sys.argv[6]) if len(sys.argv) > 6 else 0.06) else 1)
