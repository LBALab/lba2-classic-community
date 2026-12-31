# The light of the flat-lit textured polygons, through Fill_Poly in every bank.
# The ASM equivalence tests call each filler by itself, without the light its
# Jmp_ function gives it.
add_executable(test_flat_texture_light test_flat_texture_light.cpp)
target_include_directories(test_flat_texture_light PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/tests)
target_compile_definitions(test_flat_texture_light PRIVATE "TEST_SOURCE_ROOT=\"${CMAKE_SOURCE_DIR}/\"")
target_link_libraries(test_flat_texture_light PRIVATE poly svg sys)
set_target_properties(test_flat_texture_light PROPERTIES CXX_STANDARD 11)
add_test(NAME test_flat_texture_light COMMAND test_flat_texture_light)
register_host_test(test_flat_texture_light)
