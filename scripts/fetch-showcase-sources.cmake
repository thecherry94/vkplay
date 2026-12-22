# Downloads the photographs behind some of the showcase scene's textures from
# Poly Haven (all CC0) into assets/downloaded/showcase_sources. Only needed
# to run tools/make_showcase again; the finished textures are committed.
#   cmake -P scripts/fetch-showcase-sources.cmake
set(url https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k)
set(out ${CMAKE_CURRENT_LIST_DIR}/../assets/downloaded/showcase_sources)

set(list ${CMAKE_CURRENT_LIST_DIR}/showcase.sha256)
include(${CMAKE_CURRENT_LIST_DIR}/fetch-polyhaven.cmake)
