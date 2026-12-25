add_executable(test_key_names
    test_key_names.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/KEY_NAMES.CPP)

target_include_directories(test_key_names PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
)

# Variadic macros, as the other host tests that need C++11 are pinned.
set_target_properties(test_key_names PROPERTIES CXX_STANDARD 11)

add_test(NAME test_key_names COMMAND test_key_names)

register_host_test(test_key_names)
