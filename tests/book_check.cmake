# Keeps the book honest: every chapter is in the table of contents, has the
# standard sections, and every reference to code, files or figures resolves.
#   cmake -DBOOK_DIR=<repo>/docs/book -DREPO_DIR=<repo> -P book_check.cmake
#
# References inside chapters:
#   {{code: src/base/camera.cpp#projection}}   a region between the marker lines
#                                              "book-begin: projection" and "book-end: projection"
#   {{file: src/scenes/triangle/triangle.slang}}   a whole file
#   {{figure: figures/00-triangle.png}}            a picture, relative to docs/book
#   {{diagram: diagrams/pinhole.svg}}              a drawing, relative to docs/book
if(NOT DEFINED BOOK_DIR OR NOT DEFINED REPO_DIR)
    message(FATAL_ERROR "book_check.cmake needs -DBOOK_DIR=... and -DREPO_DIR=...")
endif()

set(problems "")
macro(problem text)
    string(APPEND problems "  ${text}\n")
endmacro()

set(sections "## Why" "## The idea" "## The details" "## In our code" "## Checking it" "## What went wrong"
             "## Further reading")

# A region is two marker lines, each a comment holding nothing else:
#     // book-begin: name        (# instead of // in CMake and PowerShell)
#     // book-end: name
# Exactly one of each, the begin before the end. A marker that is merely
# mentioned inside a sentence does not count.
function(check_region chapter path region)
    file(READ "${REPO_DIR}/${path}" source)
    # Give every line its own newline on both sides, so that a pattern
    # anchored on newlines also finds markers on consecutive lines.
    string(REPLACE "\r" "" source "${source}")
    string(REPLACE "\n" "\n\n" source "\n${source}\n")

    set(begin_line "\n[ \t]*(//|#)[ \t]*book-begin: ${region}[ \t]*\n")
    set(end_line "\n[ \t]*(//|#)[ \t]*book-end: ${region}[ \t]*\n")
    string(REGEX MATCHALL "${begin_line}" begins "${source}")
    string(REGEX MATCHALL "${end_line}" ends "${source}")
    list(LENGTH begins begin_count)
    list(LENGTH ends end_count)

    set(found "")
    if(NOT begin_count EQUAL 1)
        string(APPEND found "  ${chapter}: '${path}' has ${begin_count} marker lines 'book-begin: ${region}' for region '${region}', expected 1\n")
    endif()
    if(NOT end_count EQUAL 1)
        string(APPEND found "  ${chapter}: '${path}' has ${end_count} marker lines 'book-end: ${region}' for region '${region}', expected 1\n")
    endif()
    if(begin_count EQUAL 1 AND end_count EQUAL 1)
        string(REGEX MATCH "${begin_line}" begin_text "${source}")
        string(REGEX MATCH "${end_line}" end_text "${source}")
        string(FIND "${source}" "${begin_text}" begin_at)
        string(FIND "${source}" "${end_text}" end_at)
        if(end_at LESS begin_at)
            string(APPEND found "  ${chapter}: in '${path}' the end marker of region '${region}' comes before its begin marker\n")
        endif()
    endif()
    if(found)
        set(problems "${problems}${found}" PARENT_SCOPE)
    endif()
endfunction()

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
    # All sections, each after the one before it. Foreword and introduction
    # (00-front) teach no technique and have none.
    set(previous_at -1)
    set(expected_sections ${sections})
    if(chapter MATCHES "^00-front/")
        set(expected_sections "")
    endif()
    # A chapter may give its reader something to do, and then it does so there.
    string(FIND "${text}" "\n## Try it yourself\n" at)
    if(NOT at EQUAL -1)
        list(INSERT expected_sections 6 "## Try it yourself")
    endif()
    foreach(section ${expected_sections})
        string(FIND "${text}" "\n${section}\n" at)
        if(at EQUAL -1)
            problem("${chapter}: section '${section}' is missing")
        elseif(at LESS previous_at)
            problem("${chapter}: section '${section}' is out of order")
        else()
            set(previous_at ${at})
        endif()
    endforeach()

    string(REGEX MATCHALL "{{(code|file|figure|diagram): [^}\n]+}}" refs "${text}")

    # Anything else that starts like a reference is a mistake: a misspelt
    # kind, a missing space, a missing brace. Remove the good ones and see
    # what is left.
    string(REGEX REPLACE "{{(code|file|figure|diagram): [^}\n]+}}" "" leftover "${text}")
    string(REGEX MATCHALL "{{[^\n]*" strays "${leftover}")
    foreach(stray ${strays})
        problem("${chapter}: '${stray}' is not a reference (expected {{code: path#region}}, {{file: path}}, {{figure: path}} or {{diagram: path}})")
    endforeach()

    foreach(ref ${refs})
        math(EXPR reference_count "${reference_count} + 1")
        string(REGEX REPLACE "^{{([a-z]+): (.*)}}$" "\\1" kind "${ref}")
        string(REGEX REPLACE "^{{([a-z]+): (.*)}}$" "\\2" target "${ref}")
        string(STRIP "${target}" target)

        if(kind STREQUAL "figure")
            if(NOT EXISTS "${BOOK_DIR}/${target}")
                problem("${chapter}: figure '${target}' does not exist")
            endif()
        elseif(kind STREQUAL "diagram")
            if(NOT target MATCHES "^diagrams/[A-Za-z0-9_-]+[.]svg$" OR NOT EXISTS "${BOOK_DIR}/${target}")
                problem("${chapter}: diagram '${target}' does not exist (expected diagrams/name.svg)")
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
            check_region("${chapter}" "${path}" "${region}")
        endif()
    endforeach()
endforeach()

list(LENGTH chapters chapter_count)
if(chapter_count EQUAL 0)
    # A wrong BOOK_DIR must not look like a clean book.
    problem("no chapters found under '${BOOK_DIR}'")
endif()
if(problems)
    message(FATAL_ERROR "book check failed:\n${problems}")
endif()
message("book ok: ${chapter_count} chapters, ${reference_count} references")
