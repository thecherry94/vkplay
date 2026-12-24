# Every setting (--set name=value) has one meaning. A scene asks for them one after the other
# (`name == "rain"`), so of two with the same name the second is never reached, and nothing says so:
# that is how the wind of the clouds and the gusts in the lane met in one merge, without a conflict.
#   cmake -DDIR=<repo>/src/scenes -P settings_once.cmake
file(GLOB files ${DIR}/*/*.cpp)
set(count 0)
foreach(file IN LISTS files)
    file(READ ${file} text)
    string(REGEX MATCHALL "name == \"[a-z0-9_]+\"" found "${text}")
    set(seen "")
    foreach(one IN LISTS found)
        if(one IN_LIST seen)
            message(SEND_ERROR "two settings in ${file}: ${one}")
        endif()
        list(APPEND seen "${one}")
        math(EXPR count "${count} + 1")
    endforeach()
endforeach()
if(count LESS 60)
    message(FATAL_ERROR "only ${count} settings found: are they asked for in another way now?")
endif()
message("${count} settings, each with one meaning")
