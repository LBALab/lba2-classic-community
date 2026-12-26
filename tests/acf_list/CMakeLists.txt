add_executable(test_acf_list test_acf_list.cpp)

target_include_directories(test_acf_list PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
)

set_target_properties(test_acf_list PROPERTIES CXX_STANDARD 11)

add_test(NAME test_acf_list COMMAND test_acf_list)

register_host_test(test_acf_list)
