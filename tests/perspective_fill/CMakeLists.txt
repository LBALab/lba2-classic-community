# The perspective texture fillers (POLYTEXZ.CPP, POLYTZG.CPP) drawing whole
# polygons through Fill_Poly. tests/pol_work holds each of them to the assembly
# in the 32-bit Docker leg; this draws with them on the host.
add_executable(test_perspective_fill test_perspective_fill.cpp)
target_include_directories(test_perspective_fill PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/tests/pol_work # poly_test_fixture.h
)
target_link_libraries(test_perspective_fill PRIVATE poly svg sys)
set_target_properties(test_perspective_fill PROPERTIES CXX_STANDARD 11)
add_test(NAME test_perspective_fill COMMAND test_perspective_fill)
register_host_test(test_perspective_fill)
