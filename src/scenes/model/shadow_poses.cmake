# The poses from which shadows are judged, one place for the checker's own
# tests (CMakeLists.txt) and those against the renderer (shadow_tests.cmake).
# Shadows fall towards -X -Z, so most cameras stand there and look back.
set(SHADOW_POSES wide box shelf post holes sheets room near middle far)
set(SHADOW_wide    "hard:-5,4,-6,-139.4,-20.8")          # everything
set(SHADOW_box     "hard:1.3,0.45,-0.35,-150,-35")       # the box's foot and its shadow's edge
set(SHADOW_shelf   "hard:-1.95,0.16,-1.25,-135,-22")     # 20 mm of air under a 4 mm shelf
set(SHADOW_post    "hard:-1.9,0.3,1.0,-140,-28")         # a 20 mm post's foot
set(SHADOW_holes   "hard:1.9,1.9,-5,-150,-45")           # the holes' pattern on the ground
set(SHADOW_sheets  "hard:-1.5,1.8,-5,-150,-35")          # one-sided sheets, facing away and facing the sun
set(SHADOW_room    "room:4.6,1.2,5.1,-135,-30")          # inside, looking at the sunny corner
set(SHADOW_near    "speckle:-130.4,6.4,-100.3,45,-40")   # the tilted plane from 1.5 m
set(SHADOW_middle  "speckle:-138,33,-106,45,-45")        # from 30 m, with its edge in view
set(SHADOW_far     "speckle:-630,625,-700,-140.2,-38.4") # from 1 km
set(SHADOW_soft    "soft:0.6,1.4,-1.2,-150,-35")         # the box's shadow under a large sun
