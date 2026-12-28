# cmake/CompilerWarnings.cmake
# Warning flags for SonarPractice's own targets.
#
# Include after Dependencies.cmake and before the first own target: directory options only
# reach targets created afterwards, so third-party code is not affected.

if(MSVC)
    set(_sonarp_warnings /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(_sonarp_warnings
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wdouble-promotion
        -Wold-style-cast
        -Wcast-align
        -Wcast-qual
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wformat=2
        -Wimplicit-fallthrough
        -Wnull-dereference
        -Wextra-semi
        -Wundef
    )
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        list(APPEND _sonarp_warnings
            -Wduplicated-cond
            -Wduplicated-branches
            -Wlogical-op
        )
    endif()
else()
    set(_sonarp_warnings)
endif()

# C++ only: the Windows resource compiler must not receive these flags.
foreach(_sonarp_warning IN LISTS _sonarp_warnings)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:${_sonarp_warning}>")
endforeach()
unset(_sonarp_warning)
unset(_sonarp_warnings)
