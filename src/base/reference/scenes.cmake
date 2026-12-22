# The scenes both path tracers are shown. The committed references
# (tests/references) are made from this list by scripts/make-references.cmake;
# the tests here and those of the renderer
# (src/scenes/model/reference_tests.cmake) read it too.
#   <file> <light> <pose> [options of the reference program]
# Light: sun+sky (the renderer's defaults), sky (without the sun), dark
# (no sun, black.hdr around), white (no sun, white.hdr around).
set(REFERENCE_SIZE 96x96)
set(REFERENCE_SAMPLES 32768)

# Metals are made with the light that bounces between microfacets (Kulla and
# Conty), as pbr.slang gets it in step 4. Without it: the two "_plain" ones.

# With an answer known exactly, on which the CPU tracer itself was proven.
set(REFERENCE_floor floor sun+sky 0,2.6,2.2,0,-52 --multi-scatter kulla-conty)
set(REFERENCE_sphere sphere dark 0.6,0.3,0.2,60,0)
set(REFERENCE_squares squares dark 0.55,0.75,1.15,25,-24)
set(REFERENCE_mirror mirror dark 0,1.2,1.2,0,-35)
# Small mixtures.
set(REFERENCE_corner corner sun+sky 3.3,2,0.4,74,-22)
set(REFERENCE_sheet sheet sun+sky 0.2,0.6,2.7,2,3)
set(REFERENCE_metals metals sky 0,1.3,2.9,0,-18 --multi-scatter kulla-conty)
set(REFERENCE_panel panel dark 0,1.2,1.45,0,-3 --multi-scatter kulla-conty)
# Light scattered at most twice: is the limit counted right?
set(REFERENCE_corner2 corner sun+sky 3.3,2,0.4,74,-22 --bounces 2)
# Rough metals.
set(REFERENCE_rough rough sky 0,1.3,2.9,0,-18 --multi-scatter kulla-conty)
set(REFERENCE_SCENES floor sphere squares mirror corner sheet metals panel corner2 rough)
set(REFERENCE_floor_plain floor sun+sky 0,2.6,2.2,0,-52)
set(REFERENCE_metals_plain metals sky 0,1.3,2.9,0,-18)
set(REFERENCE_PLAIN_SCENES floor_plain metals_plain)

# No reference needed: every pixel must be 1.
set(REFERENCE_furnace furnace white 0.2,1,3.2,0,-14)

# Sets <prefix>_file, _light, _pose and _options for one of the names above.
macro(reference_scene prefix name)
    set(${prefix}_options ${REFERENCE_${name}})
    list(POP_FRONT ${prefix}_options ${prefix}_file ${prefix}_light ${prefix}_pose)
endmacro()
