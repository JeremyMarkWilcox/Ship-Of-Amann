# The build's name for the reports (port/report.h), run on every build (CMakeLists.txt: amann_build_stamp):
# the commit, plus "-dirty" when tracked files have uncommitted changes, written to OUT as
#   #define AMANN_BUILD "<name>"
# only when it changed, so port/main.cpp recompiles only after a commit (or the first edit after one).
#   cmake -DSOURCE_DIR=<repo> -DOUT=<header> -P cmake/BuildStamp.cmake
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY "${SOURCE_DIR}"
                OUTPUT_VARIABLE name OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE result)
if(NOT result EQUAL 0 OR name STREQUAL "")
    set(name "unknown")
else()
    execute_process(COMMAND git status --porcelain --untracked-files=no WORKING_DIRECTORY "${SOURCE_DIR}"
                    OUTPUT_VARIABLE changes OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT changes STREQUAL "")
        string(APPEND name "-dirty")
    endif()
endif()
set(text "#define AMANN_BUILD \"${name}\"\n")
set(old "")
if(EXISTS "${OUT}")
    file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL text)
    file(WRITE "${OUT}" "${text}")
    message(STATUS "Build name: ${name}")
endif()
