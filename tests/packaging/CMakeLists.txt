# Host-only check that the packaging templates and the binary take the app's
# identifier from the same variable. Pure CMake-level test: no compiler, no
# binary launch.
add_test(NAME test_app_id
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DOUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/app_id
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_app_id.cmake)
set_tests_properties(test_app_id PROPERTIES LABELS host_quick)
