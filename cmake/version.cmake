# cmake/version.cmake — writes plan2040_version.h with the firmware version,
# at every build (CMakeLists.txt's plan2040_version target runs it):
#
#   #define PLAN2040_VERSION "LH20261130-c574748"
#   #define PLAN2040_RELEASE "v1.0+3"
#
# VERSION: LH + the date of the last commit + its short hash, so a boot log
# names the exact source in git; a "+" at the end when built with
# uncommitted changes. Without git: "LHunknown".
#
# RELEASE: the readable name, from the last release tag (`git tag v1.0` on
# a tested commit, pushed): "v1.0" exactly on it, "v1.0+3" three commits
# after it, a "*" at the end for uncommitted changes ("v1.0*", "v1.0+3*");
# "dev" with no release tag yet, "unknown" without git (2026-12-10: the
# babywarmer's power-up screen shows it; the hash is too hard to read in
# 2 s). Only tags v<digit>... count.
#
# The file is only rewritten when the text changes, so an unchanged version
# rebuilds nothing.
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

set(release "unknown")
if(NOT r1 AND NOT r2 AND date AND hash)
    execute_process(COMMAND git -C ${SRC} describe --tags --long --match "v[0-9]*"
                    OUTPUT_VARIABLE desc OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE r3)
    if(r3 OR NOT desc)
        set(release "dev")
    elseif(desc MATCHES "^(.+)-([0-9]+)-g[0-9a-f]+$")       # v1.0-3-gc574748
        set(release "${CMAKE_MATCH_1}")
        if(NOT CMAKE_MATCH_2 STREQUAL "0")
            string(APPEND release "+${CMAKE_MATCH_2}")
        endif()
    else()
        set(release "dev")
    endif()
    if(dirty)
        string(APPEND release "*")
    endif()
endif()

set(text "// plan2040_version.h: written by cmake/version.cmake at every build. Don't edit.\n#define PLAN2040_VERSION \"${version}\"\n#define PLAN2040_RELEASE \"${release}\"\n")
if(EXISTS ${OUT})
    file(READ ${OUT} old)
endif()
if(NOT "${old}" STREQUAL "${text}")
    file(WRITE ${OUT} "${text}")
endif()
