add_executable(test_menu_labels
    test_menu_labels.cpp
    ${MENU_LABELS_CPP}
)

target_include_directories(test_menu_labels PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
)

set_target_properties(test_menu_labels PROPERTIES CXX_STANDARD 11)

add_test(NAME test_menu_labels COMMAND test_menu_labels)

register_host_test(test_menu_labels)

# More options' group texts against its groups, both ways (test_more_groups.cpp). Reads the
# files, links nothing of the engine.
add_executable(test_more_groups test_more_groups.cpp)
lba2_test_device_data(SOURCES/MENU_LABELS.TSV SOURCES/MENU_HELP.TSV SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP)
target_compile_definitions(test_more_groups PRIVATE TEST_DATA_ROOT="${LBA2_TEST_DATA_ROOT}/")
set_target_properties(test_more_groups PROPERTIES CXX_STANDARD 11)
add_test(NAME test_more_groups COMMAND test_more_groups)
register_host_test(test_more_groups)
