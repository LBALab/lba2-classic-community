# The interior view's scale for a frame height (SOURCES/ISOVIEW.H). Header-only,
# like the exterior view's test.
add_executable(test_isoview test_isoview.cpp)

target_include_directories(test_isoview PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES  # ISOVIEW.H
    ${CMAKE_SOURCE_DIR}/LIB386/H # SYSTEM/ADELINE_TYPES.H (S32)
    ${CMAKE_SOURCE_DIR}/tests    # test_harness.h
)
set_target_properties(test_isoview PROPERTIES CXX_STANDARD 11)

add_test(NAME test_isoview COMMAND test_isoview)
register_host_test(test_isoview)
