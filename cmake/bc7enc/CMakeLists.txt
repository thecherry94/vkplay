# The texture encoder (bc7enc_rdo, fetched by the main CMakeLists.txt): three
# files of it, without the ones that need Intel's ISPC compiler. Always
# optimised: unoptimised, encoding the textures of one scene takes minutes.
string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")   # excludes /O2
string(REPLACE "/Od" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
add_library(bc7enc STATIC
    ${bc7enc_SOURCE_DIR}/bc7enc.cpp
    ${bc7enc_SOURCE_DIR}/rgbcx.cpp
    ${bc7enc_SOURCE_DIR}/bc7decomp.cpp)   # the decoder, to measure quality
target_include_directories(bc7enc SYSTEM PUBLIC ${bc7enc_SOURCE_DIR})
target_compile_options(bc7enc PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/O2;/w,-O2;-w>)
target_compile_definitions(bc7enc PRIVATE NDEBUG)
