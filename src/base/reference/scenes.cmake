# The scenes both path tracers are shown. The committed references
# (tests/references) are made from this list by scripts/make-references.cmake;
# the tests here and those of the renderer
# (src/scenes/model/reference_tests.cmake) read it too.
#   <file> <light> <pose> [options of the reference program]
# Light: sun+sky (the renderer's defaults), sky (without the sun), dark
# (no sun, black.hdr around), white (no sun, white.hdr around).
set(REFERENCE_SIZE 96x96)
set(REFERENCE_SAMPLES 32768)

# The same agreements as the renderer: its material, and light scattered at
# most 16 times (kMaxBounces). Without the light that bounces between
# microfacets, and without a limit: the two "_plain" ones.
set(as_rendered --multi-scatter renderer --bounces 16)

# With an answer known exactly, on which the CPU tracer itself was proven.
set(REFERENCE_floor floor sun+sky 0,2.6,2.2,0,-52 ${as_rendered})
set(REFERENCE_sphere sphere dark 0.6,0.3,0.2,60,0 ${as_rendered})
set(REFERENCE_squares squares dark 0.55,0.75,1.15,25,-24 ${as_rendered})
set(REFERENCE_mirror mirror dark 0,1.2,1.2,0,-35 ${as_rendered})
# Small mixtures.
set(REFERENCE_corner corner sun+sky 3.3,2,0.4,74,-22 ${as_rendered})
set(REFERENCE_sheet sheet sun+sky 0.2,0.6,2.7,2,3 ${as_rendered})
set(REFERENCE_metals metals sky 0,1.3,2.9,0,-18 ${as_rendered})
set(REFERENCE_panel panel dark 0,1.2,1.45,0,-3 ${as_rendered})
set(REFERENCE_lamps lamps dark 0.3,1.15,2.6,6,-12 ${as_rendered})
# Light scattered at most twice: is the limit counted right?
set(REFERENCE_corner2 corner sun+sky 3.3,2,0.4,74,-22 --multi-scatter renderer --bounces 2)
# The same where things glow: is what they send counted after the last
# scattering too?
set(REFERENCE_sphere1 sphere dark 0.6,0.3,0.2,60,0 --multi-scatter renderer --bounces 1)
set(REFERENCE_squares2 squares dark 0.55,0.75,1.15,25,-24 --multi-scatter renderer --bounces 2)
set(REFERENCE_lamps1 lamps dark 0.3,1.15,2.6,6,-12 --multi-scatter renderer --bounces 1)
# Sun, sky and lamps at once: whoever asks only one of them must weigh it for
# all. Many bounces, and two, where the last surface matters most.
set(REFERENCE_lamps_day lamps sun+sky 0.3,1.15,2.6,6,-12 ${as_rendered})
set(REFERENCE_lamps_day2 lamps sun+sky 0.3,1.15,2.6,6,-12 --multi-scatter renderer --bounces 2)
# Rough metals.
set(REFERENCE_rough rough sky 0,1.3,2.9,0,-18 ${as_rendered})
# Normal maps on things that are stretched and mirrored: do all ways to a
# surface mean the same axes?
set(REFERENCE_relief relief sun+sky 0,1.3,2.6,0,-14 ${as_rendered})
# Dents and bumps seen flat. In white light the floor should be nearly white:
# what a bump throws into the ground is lost, unless bumps that lean too far are
# straightened (seen_normal in pbr.slang).
set(REFERENCE_bumps bumps white 0,0.5,1.5,0,-12 ${as_rendered})
# Thin glass: smooth panes before a glowing wall, by the edge of the second one;
# one between a lamp and metal that finds that lamp by itself as well as anybody
# who looks for it, so that both ways have to be weighed rightly;
# a room with tinted panes, one with a picture, two in a row, a lamp under a hood
# of glass, by day and by night.
set(REFERENCE_panes panes dark 100,0.6,0.8,4,-14 ${as_rendered})
set(REFERENCE_panes_metal panes dark 400,0.9,1.6,0,-32 ${as_rendered})
set(REFERENCE_glass glass sun+sky 0.3,1.25,2.7,6,-14 ${as_rendered})
set(REFERENCE_glass_night glass dark 0.3,1.25,2.7,6,-14 ${as_rendered})
# Closed bodies of glass, and water in a tank, by a large sun and by a lamp. What light does behind
# them nobody can aim at, so it has to be large to be found.
set(REFERENCE_bottles bottles sun+sky 0.1,1.35,2.45,3,-24 ${as_rendered} --sun-size 24)
set(REFERENCE_bottles_night bottles dark 0.1,1.35,2.45,3,-24 ${as_rendered})
# Something that glows in water: what gets out is weaker by the square of the index of refraction.
set(REFERENCE_clear clear dark 500,1.2,1.0,0,-60 ${as_rendered})
# Leaves that light goes through, by day and by a lamp behind one of them, and a floor without a skin.
set(REFERENCE_leaves leaves sun+sky 400,1.1,2.4,0,-14 ${as_rendered})
set(REFERENCE_leaves_night leaves dark 400,1.1,2.4,0,-14 ${as_rendered})
# The same leaves from the side the sun does not shine on, as grass is seen against the light.
set(REFERENCE_leaves_behind leaves sun+sky 398.55,0.55,-1.3,-135,3 ${as_rendered})
# Things without a skin where there are no leaves: the real-time paths have a cheaper shader for them.
set(REFERENCE_bare bare sun+sky 0,1.1,2.6,0,-14 ${as_rendered})
# Round things from few triangles, grazed by the sun.
set(REFERENCE_round round sun+sky -1.75,1.2,1.95,-42,-15 ${as_rendered})
# Lamps without triangles, each in a ball that glows. The reference finds the balls by chance and knows nothing of the lamps; the renderer has both, and must not count their
# light twice.
set(REFERENCE_bodies bodies dark 0,0.9,1.9,0,-16 ${as_rendered})
# Light from everywhere: whatever does not vanish in it gains or loses energy.
# Smooth metals in the first, rough ones in the second. The reference for the
# second is not quite white, because it uses the same fitted polynomials as
# the renderer: comparing the two cannot show how good that fit is. For this
# the pictures are compared with white itself (reference_tests.cmake), and
# test_pbr compares the fit with its integral.
set(REFERENCE_furnace furnace white 0.2,1,3.2,0,-14 ${as_rendered})
set(REFERENCE_furnace_rough furnace_rough white 0.2,1,3.2,0,-14 ${as_rendered})
set(REFERENCE_SCENES floor sphere squares mirror corner sheet relief metals panel lamps bumps corner2 sphere1 squares2 lamps1 lamps_day lamps_day2 rough panes panes_metal glass glass_night bottles bottles_night clear leaves leaves_night leaves_behind bare round bodies furnace furnace_rough)
set(REFERENCE_floor_plain floor sun+sky 0,2.6,2.2,0,-52)
set(REFERENCE_metals_plain metals sky 0,1.3,2.9,0,-18)
set(REFERENCE_PLAIN_SCENES floor_plain metals_plain)

# Sets <prefix>_file, _light, _pose and _options for one of the names above.
macro(reference_scene prefix name)
    set(${prefix}_options ${REFERENCE_${name}})
    list(POP_FRONT ${prefix}_options ${prefix}_file ${prefix}_light ${prefix}_pose)
endmacro()
