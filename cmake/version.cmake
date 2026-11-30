# cmake/version.cmake — writes plan2040_version.h with the firmware version,
# at every build (CMakeLists.txt's plan2040_version target runs it):
#
#   #define PLAN2040_VERSION "LH20261130-c574748"
#
# LH + the date of the last commit + its short hash, so a boot log names the
# exact source in git; a "+" at the end when built with uncommitted changes.
# Without git: "LHunknown". The file is only rewritten when the text changes,
# so an unchanged version rebuilds nothing.
#
#   cmake -DSRC=<source dir> -DOUT=<header> -P cmake/version.cmake

set(prefix "LH")
execute_process(COMMAND git -C ${SRC} log -1 --format=%cd --date=format:%Y%m%d
                OUTPUT_VARIABLE date OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE r1)
execute_process(COMMAND git -C ${SRC} log -1 --format=%h
                OUTPUT_VARIABLE hash OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE r2)
if(r1 OR r2 OR NOT date OR NOT hash)
    set(version "${prefix}unknown")
else()
    set(version "${prefix}${date}-${hash}")
    execute_process(COMMAND git -C ${SRC} diff --quiet HEAD -- RESULT_VARIABLE dirty ERROR_QUIET)
    if(dirty)
        string(APPEND version "+")
    endif()
endif()

set(text "// plan2040_version.h: written by cmake/version.cmake at every build. Don't edit.\n#define PLAN2040_VERSION \"${version}\"\n")
if(EXISTS ${OUT})
    file(READ ${OUT} old)
endif()
if(NOT "${old}" STREQUAL "${text}")
    file(WRITE ${OUT} "${text}")
endif()
