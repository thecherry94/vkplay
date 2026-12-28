"""From the shape of a raider to its file: python words, a draft without textures, or the whole thing with its paint."""
import sys
import time

import bpy

T0 = time.time()


def log(text):
    print(f"[{time.time() - T0:6.1f} s] {text}", flush=True)


def main(build):
    words = sys.argv[sys.argv.index("--") + 1:]
    wish = dict(w.split("=", 1) for w in words[1:])
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing)
    ship = build()
    log("built")
    ship.gather(cull="nocull" not in wish, log=log)
    ship.sides()
    if "draft" in wish:
        import draft
        draft.finish(ship, words[0], log)
    else:
        import paint_raiders
        paint_raiders.finish(ship, words[0], int(wish.get("size", 2048)), log)
    log("done")
