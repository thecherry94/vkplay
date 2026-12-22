# Downloads the photographs behind some of the textures of "the umbrella
# mender's lane" from Poly Haven (all CC0) into assets/downloaded/night_alley_sources.
# Only needed to run tools/night_alley again; the finished textures are committed.
#   cmake -P scripts/fetch-night-alley-sources.cmake
set(url https://dl.polyhaven.org/file/ph-assets/Textures/jpg)
set(out ${CMAKE_CURRENT_LIST_DIR}/../assets/downloaded/night_alley_sources)
set(list ${CMAKE_CURRENT_LIST_DIR}/night_alley.sha256)
include(${CMAKE_CURRENT_LIST_DIR}/fetch-polyhaven.cmake)
