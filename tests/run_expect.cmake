# Run a command and check its exit code and output.
#   cmake -DCMD="exe;arg;arg" -DEXPECT_CODE=<n> [-DEXPECT_REGEX=<re>] [-DREFUSE_REGEX=<re>]
#         [-DWORKDIR=<dir>] -P run_expect.cmake
if(NOT DEFINED CMD OR NOT DEFINED EXPECT_CODE)
    message(FATAL_ERROR "run_expect.cmake needs -DCMD=... and -DEXPECT_CODE=...")
endif()

set(workdir_args "")
if(DEFINED WORKDIR)
    file(MAKE_DIRECTORY "${WORKDIR}")
    set(workdir_args WORKING_DIRECTORY "${WORKDIR}")
endif()

# The OBS capture layer hooks every Vulkan program and prints loader warnings.
set(ENV{DISABLE_VULKAN_OBS_CAPTURE} 1)

execute_process(
    COMMAND ${CMD}
    ${workdir_args}
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE out
)
message("${out}")

if(NOT code STREQUAL EXPECT_CODE)
    message(FATAL_ERROR "expected exit code ${EXPECT_CODE}, got ${code}")
endif()
if(DEFINED EXPECT_REGEX AND NOT out MATCHES "${EXPECT_REGEX}")
    message(FATAL_ERROR "output does not match '${EXPECT_REGEX}'")
endif()
if(DEFINED REFUSE_REGEX AND out MATCHES "${REFUSE_REGEX}")
    message(FATAL_ERROR "'${CMAKE_MATCH_0}' must not appear in the output")
endif()
