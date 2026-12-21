# Keeps the book honest: every chapter is in the table of contents, has the
# standard sections, and every reference to code, files or figures resolves.
#   cmake -DBOOK_DIR=<repo>/docs/book -DREPO_DIR=<repo> -P book_check.cmake
#
# References inside chapters:
#   {{code: src/base/camera.cpp#projection}}   a region between
#                                              "book-begin: projection" and "book-end: projection"
#   {{file: src/scenes/triangle/triangle.slang}}   a whole file
#   {{figure: figures/00-triangle.png}}            a picture, relative to docs/book
if(NOT DEFINED BOOK_DIR OR NOT DEFINED REPO_DIR)
    message(FATAL_ERROR "book_check.cmake needs -DBOOK_DIR=... and -DREPO_DIR=...")
endif()

set(problems "")
macro(problem text)
    string(APPEND problems "  ${text}\n")
endmacro()

set(sections "## Why" "## The idea" "## The details" "## In our code" "## Checking it" "## What went wrong"
             "## Further reading")

file(READ "${BOOK_DIR}/toc.md" toc)
file(GLOB chapters RELATIVE "${BOOK_DIR}" "${BOOK_DIR}/*/*.md")
list(SORT chapters)

# Every chapter the table of contents names must exist.
string(REGEX MATCHALL "\\(([^()]+\\.md)\\)" toc_links "${toc}")
foreach(link ${toc_links})
    string(REGEX REPLACE "^\\((.*)\\)$" "\\1" link "${link}")
    if(NOT EXISTS "${BOOK_DIR}/${link}")
        problem("toc.md: names '${link}', which does not exist")
    endif()
endforeach()

set(reference_count 0)
foreach(chapter ${chapters})
    file(READ "${BOOK_DIR}/${chapter}" text)

    string(FIND "${toc}" "(${chapter})" at)
    if(at EQUAL -1)
        problem("${chapter}: not listed in toc.md")
    endif()
    foreach(section ${sections})
        string(FIND "${text}" "\n${section}\n" at)
        if(at EQUAL -1)
            problem("${chapter}: section '${section}' is missing")
        endif()
    endforeach()

    string(REGEX MATCHALL "{{(code|file|figure): [^}]+}}" refs "${text}")
    foreach(ref ${refs})
        math(EXPR reference_count "${reference_count} + 1")
        string(REGEX REPLACE "^{{([a-z]+): (.*)}}$" "\\1" kind "${ref}")
        string(REGEX REPLACE "^{{([a-z]+): (.*)}}$" "\\2" target "${ref}")
        string(STRIP "${target}" target)

        if(kind STREQUAL "figure")
            if(NOT EXISTS "${BOOK_DIR}/${target}")
                problem("${chapter}: figure '${target}' does not exist")
            endif()
        elseif(kind STREQUAL "file")
            if(NOT EXISTS "${REPO_DIR}/${target}" OR IS_DIRECTORY "${REPO_DIR}/${target}")
                problem("${chapter}: file '${target}' does not exist")
            endif()
        else()
            if(NOT target MATCHES "^([^#]+)#([a-z0-9-]+)$")
                problem("${chapter}: '${ref}' is not of the form path#region")
                continue()
            endif()
            set(path "${CMAKE_MATCH_1}")
            set(region "${CMAKE_MATCH_2}")
            if(NOT EXISTS "${REPO_DIR}/${path}")
                problem("${chapter}: file '${path}' does not exist (region '${region}')")
                continue()
            endif()
            file(READ "${REPO_DIR}/${path}" source)
            # The name must end there: "frame" is not found in "frame-slots".
            if(NOT source MATCHES "book-begin: ${region}([^a-z0-9-]|$)")
                problem("${chapter}: '${path}' has no 'book-begin: ${region}'")
            elseif(NOT source MATCHES "book-end: ${region}([^a-z0-9-]|$)")
                problem("${chapter}: '${path}' has no 'book-end: ${region}'")
            endif()
        endif()
    endforeach()
endforeach()

list(LENGTH chapters chapter_count)
if(problems)
    message(FATAL_ERROR "book check failed:\n${problems}")
endif()
message("book ok: ${chapter_count} chapters, ${reference_count} references")
