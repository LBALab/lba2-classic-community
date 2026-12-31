# Scenery close to the camera (fix_near_scenery): the cut itself
# (LIB386/pol_work/NEARCUT.CPP) and what hides the hero (NEARSCENERY_COVER.H).
# Host only: neither is in the original.
add_executable(test_near_cut test_near_cut.cpp)
target_include_directories(test_near_cut PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H)
target_link_libraries(test_near_cut PRIVATE poly svg sys 3D lba2_platform)
add_test(NAME test_near_cut COMMAND test_near_cut)
register_host_test(test_near_cut)

add_executable(test_near_cover test_near_cover.cpp)
target_include_directories(test_near_cover PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/SOURCES)
add_test(NAME test_near_cover COMMAND test_near_cover)
register_host_test(test_near_cover)
