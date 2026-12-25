# Tests the book check itself: run it on a book that is broken on purpose
# (tests/book_fixtures/bad) and require every defect to be reported.
#   cmake -DTESTS_DIR=<repo>/tests -P book_check_selftest.cmake
if(NOT DEFINED TESTS_DIR)
    message(FATAL_ERROR "book_check_selftest.cmake needs -DTESTS_DIR=...")
endif()
set(fixture "${TESTS_DIR}/book_fixtures/bad")

execute_process(
    COMMAND ${CMAKE_COMMAND} -DBOOK_DIR=${fixture}/book -DREPO_DIR=${fixture} -P ${TESTS_DIR}/book_check.cmake
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE out)
message("${out}")

set(failures "")
if(code EQUAL 0)
    string(APPEND failures "  the check accepted the broken book\n")
endif()

# One line per defect in 01-broken.md; each must be named in the output.
set(expected
    "{{code:src/fake.cpp#good}}"       # no space after the colon
    "{{cdoe: src/fake.cpp#good}}"      # misspelt kind
    "{{Code: src/fake.cpp#good}}"      # capitalised kind
    "diagram 'diagrams/none.svg' does not exist"   # a drawing that is not there
    "diagram 'figures/drawn.svg' does not exist"   # there, but in the wrong folder
    "{{code: src/fake.cpp#good}"       # one closing brace
    "'reversed'"                       # end marker before begin marker
    "'prose'"                          # markers only in a sentence
    "'twice'"                          # begin marker twice
    "02-order.md: section '## The details' is out of order"
    "02-order.md: section '## Further reading' is out of order")
foreach(fragment ${expected})
    string(FIND "${out}" "${fragment}" at)
    if(at EQUAL -1)
        string(APPEND failures "  not reported: ${fragment}\n")
    endif()
endforeach()

# The one correct reference must not be complained about.
string(FIND "${out}" "'good'" at)
if(NOT at EQUAL -1)
    string(APPEND failures "  the correct region 'good' was reported as a problem\n")
endif()

if(failures)
    message(FATAL_ERROR "book check self-test failed:\n${failures}")
endif()
message("book check self-test ok: every defect was reported")
