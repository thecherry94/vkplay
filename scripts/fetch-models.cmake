# Downloads the test models from Khronos' sample repository, and environment
# photographs from Poly Haven, into assets/downloaded (ignored by Git: not all
# of the models' licences allow us to pass them on; each folder has its
# LICENSE.md). Works on every system:
#   cmake -P scripts/fetch-models.cmake
# The photographs (environments/*.hdr) are CC0, free for any use without
# credit: https://polyhaven.com/license, read on 2026-12-22. Their pages:
#   https://polyhaven.com/a/kloofendal_43d_clear_puresky   clear sky with sun
#   https://polyhaven.com/a/lebombo                        living room
# Files already there with the right checksum are kept.
set(commit 6927e3f720516e33929f0361d564a2c075f4b3d2)
set(url https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/${commit}/Models)
set(environment_url https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k)
set(out ${CMAKE_CURRENT_LIST_DIR}/../assets/downloaded)

file(STRINGS ${CMAKE_CURRENT_LIST_DIR}/models.sha256 lines)
list(LENGTH lines count)
set(failed "")
set(fetched 0)
foreach(line ${lines})
    string(REGEX MATCH "^([0-9a-f]+)  (.+)$" _ "${line}")
    set(want ${CMAKE_MATCH_1})
    set(path ${CMAKE_MATCH_2})
    if(EXISTS ${out}/${path})
        file(SHA256 ${out}/${path} have)
        if(have STREQUAL want)
            continue()
        endif()
    endif()
    set(from ${url}/${path})
    if(path MATCHES "^environments/(.+)$")
        set(from ${environment_url}/${CMAKE_MATCH_1})
    endif()
    # Downloaded under another name first, so a broken file never looks finished.
    file(DOWNLOAD ${from} ${out}/${path}.part STATUS status TLS_VERIFY ON)
    list(GET status 0 code)
    set(have "")
    if(code EQUAL 0)
        file(SHA256 ${out}/${path}.part have)
    endif()
    if(have STREQUAL want)
        file(RENAME ${out}/${path}.part ${out}/${path})
        math(EXPR fetched "${fetched} + 1")
        message("fetched ${path}")
    else()
        file(REMOVE ${out}/${path}.part)
        list(APPEND failed ${path})
    endif()
endforeach()
if(failed)
    list(JOIN failed "\n  " text)
    message(FATAL_ERROR "could not download, or wrong checksum:\n  ${text}")
endif()
message("${count} files in place, ${fetched} newly fetched")
