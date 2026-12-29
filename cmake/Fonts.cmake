# The typeface of the game's displays: Rajdhani by the Indian Type Foundry, under the SIL Open Font License. Fetched from Google's collection at a fixed version and checked; not committed. Without it the
# UI's own letters take its place, which is a warning and no error.
set(VKPLAY_FONTS_VERSION 8772f86137e17678cbd3584ca9a3c9486c3e7e50)
string(SUBSTRING ${VKPLAY_FONTS_VERSION} 0 8 fonts_short)
set(VKPLAY_FONTS_DIR "${CMAKE_SOURCE_DIR}/build/fonts-${fonts_short}" CACHE PATH "Where the typeface is kept; may be shared between checkouts")
set(fonts_files
    Rajdhani-Medium.ttf   12ff7dcfe4c206e3875ac53b1762eab57de6a2fa7f5a86c26b97b88d6591eac2
    Rajdhani-SemiBold.ttf 94bbd25a18ca665999feb05a537de9fd2b860dcfb78bbe9ca00270825bf235da
    Rajdhani-Bold.ttf     691470dd3286a14e9677940d0bf75796179841ba5215cbda1a2c8910a3226afd
    OFL.txt               f62ef357d3a1c3d27edd35a6e1ba350e8a8d13499797964eeadefbf0b3b15d1f)
while(fonts_files)
    list(POP_FRONT fonts_files name hash)
    set(file "${VKPLAY_FONTS_DIR}/${name}")
    set(found "")
    if(EXISTS "${file}")
        file(SHA256 "${file}" found)
    endif()
    if(NOT found STREQUAL hash)
        message(STATUS "fonts: downloading ${name}")
        string(RANDOM LENGTH 8 suffix)
        set(part "${file}.${suffix}.part")          # another build may be looking at the same folder
        file(DOWNLOAD "https://raw.githubusercontent.com/google/fonts/${VKPLAY_FONTS_VERSION}/ofl/rajdhani/${name}" "${part}" STATUS status INACTIVITY_TIMEOUT 30 TIMEOUT 120 TLS_VERIFY ON)
        list(GET status 0 code)
        if(code EQUAL 0)
            file(SHA256 "${part}" found)
        endif()
        if(code EQUAL 0 AND found STREQUAL hash)
            file(RENAME "${part}" "${file}")
        else()
            file(REMOVE "${part}")
            message(WARNING "fonts: ${name} could not be fetched (${status}); the displays use the UI's own letters")
            continue()
        endif()
    endif()
    file(COPY "${file}" DESTINATION "${CMAKE_BINARY_DIR}/fonts")
endwhile()
