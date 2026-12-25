# POLYGON/POLYREAL.H, the arithmetic of the polygon fillers' setup. The ASM
# equivalence tests run on 32-bit x86, where it is the x87, so the double that
# 64-bit x86 computes in has its own tests here.
add_executable(test_polyreal test_polyreal.cpp)
target_include_directories(test_polyreal PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/tests)
target_compile_definitions(test_polyreal PRIVATE "TEST_SOURCE_ROOT=\"${CMAKE_SOURCE_DIR}/\"")
set_target_properties(test_polyreal PROPERTIES CXX_STANDARD 11)
add_test(NAME test_polyreal COMMAND test_polyreal)
register_host_test(test_polyreal)

# What the fillers draw, on the host's own branch and on the portable one, which
# is the x87 on Linux and Windows. A test run on a device has no CMake to start
# the programs with, and an ARM one has only the portable branch.
if(NOT CMAKE_CROSSCOMPILING)
    get_target_property(_poly_files poly SOURCES)
    get_target_property(_poly_dir poly SOURCE_DIR)
    list(REMOVE_DUPLICATES _poly_files)
    list(TRANSFORM _poly_files PREPEND "${_poly_dir}/")
    add_library(poly_portable STATIC EXCLUDE_FROM_ALL ${_poly_files})
    target_include_directories(poly_portable PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H)
    target_compile_definitions(poly_portable PRIVATE POLYREAL_PORTABLE)

    set(_replay_files
        ${CMAKE_SOURCE_DIR}/tests/SNAPSHOT/polyrec_replay.cpp
        ${CMAKE_SOURCE_DIR}/tests/SNAPSHOT/replay_polyrec_main.cpp
    )
    foreach(_side "" "_portable")
        add_executable(polyreal_replay${_side} ${_replay_files})
        target_link_libraries(polyreal_replay${_side} PRIVATE poly${_side} snapshot poly${_side} svg sys)
        add_executable(polyreal_triangles${_side} draw_triangles.cpp)
        target_link_libraries(polyreal_triangles${_side} PRIVATE poly${_side} snapshot poly${_side} svg sys)
        foreach(_program polyreal_replay${_side} polyreal_triangles${_side})
            target_include_directories(${_program} PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H)
            set_target_properties(${_program} PROPERTIES CXX_STANDARD 11)
            add_dependencies(host_tests ${_program})
        endforeach()
    endforeach()

    add_test(NAME test_polyreal_draws
        COMMAND ${CMAKE_COMMAND}
                -DREPLAY=$<TARGET_FILE:polyreal_replay>
                -DREPLAY_PORTABLE=$<TARGET_FILE:polyreal_replay_portable>
                -DTRIANGLES=$<TARGET_FILE:polyreal_triangles>
                -DTRIANGLES_PORTABLE=$<TARGET_FILE:polyreal_triangles_portable>
                -DFIXTURES=${CMAKE_SOURCE_DIR}/tests/SNAPSHOT/fixtures
                -DOUT=${CMAKE_CURRENT_BINARY_DIR}/draws
                -P ${CMAKE_CURRENT_SOURCE_DIR}/compare_draws.cmake
    )
    set_tests_properties(test_polyreal_draws PROPERTIES LABELS host_quick)
endif()
