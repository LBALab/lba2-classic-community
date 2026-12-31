# Host test for the zone box predicate (SOURCES/ZONE_GEOM.H). Header-only: no
# engine sources to link, runs anywhere (Linux/macOS/Windows CI, no retail data).
add_executable(test_zone_geom test_zone_geom.cpp)

target_include_directories(test_zone_geom PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES     # ZONE_GEOM.H
    ${CMAKE_SOURCE_DIR}/LIB386/H    # SYSTEM/ADELINE_TYPES.H (S32)
    ${CMAKE_SOURCE_DIR}/tests       # test_harness.h
)
target_compile_definitions(test_zone_geom PRIVATE
    "TEST_SOURCE_ROOT=\"${CMAKE_SOURCE_DIR}/\""
)
set_target_properties(test_zone_geom PROPERTIES CXX_STANDARD 11)

add_test(NAME test_zone_geom COMMAND test_zone_geom)
register_host_test(test_zone_geom)

# Host test for the edge between two outdoor scenes (SOURCES/SCENE_EDGE.H, #707).
add_executable(test_scene_edge test_scene_edge.cpp)

target_include_directories(test_scene_edge PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES     # SCENE_EDGE.H, ZONE_GEOM.H
    ${CMAKE_SOURCE_DIR}/LIB386/H    # SYSTEM/ADELINE_TYPES.H (S32)
    ${CMAKE_SOURCE_DIR}/tests       # test_harness.h
)
set_target_properties(test_scene_edge PROPERTIES CXX_STANDARD 11)

add_test(NAME test_scene_edge COMMAND test_scene_edge)
register_host_test(test_scene_edge)
