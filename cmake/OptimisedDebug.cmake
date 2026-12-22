# For directories that do nothing but arithmetic: include() this and their code
# is optimised in debug builds too; it is many times slower otherwise. Asserts
# and checked containers stay on. (/RTC1 cannot be combined with optimisation.)
if(MSVC)
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/Od" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/Ob0" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(APPEND CMAKE_CXX_FLAGS_DEBUG " /O2 /Ob2")
else()
    string(APPEND CMAKE_CXX_FLAGS_DEBUG " -O2")
endif()
